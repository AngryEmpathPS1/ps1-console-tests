/*
 * THE RESET SERVO (2026-11-07). A console that hangs on a test, or a
 * Unirom that stops answering, waited for somebody's hand on RESET. A hobby servo (ours: an SG90-style, brown GND / red +5 V / yellow
 * signal) mounted over the button, its signal on GP22 (GP16 until 2026-11-07, when the PSone took it: port3.c), power from VBUS (the USB's 5 V; if the Pico drops off USB when it moves,
 * the servo needs its own 5 V, ground shared).
 *
 * The usual servo signal: a pulse every 20 ms whose width sets the angle, ~500-2500 us end to end (1500 the middle). GP22 is PWM
 * slice 3 channel A; the counter runs at 1 MHz (the system clock divided down), so the level is the pulse in microseconds.
 * Where the button is depends on how it is mounted, so the firmware keeps no angles: the PC sends them (tools/picoreset.js keeps
 * the calibration). After each move the pulses stop and the servo goes limp - no hum, no heat, and no pressure left on the
 * button if a rest angle is a little off.
 *
 * Commands (settings mode over USB, wifi.c, and TCP 3337 on the network, a line each, answered with one line):
 *   V <us> [speed]             move to that pulse, hold SERVO_SETTLE_MS, limp (V 0: limp at once) - for calibrating
 *   R <rest> <press> <hold> [speed]   to <press>, hold <hold> ms, back to <rest>, limp: one press of RESET
 *   speed: us of pulse a second to glide at (20-20000; ~11 us a degree), none or 0 = at once
 *   K                          "servo idle" / "servo busy"
 */
#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/clocks.h"
#include "servo.h"

#define PIN_SERVO        22   /* the bridge's copy; our servo sat on the TAS Pico (pico-tas/servo.c, GP16) */
#define SERVO_SETTLE_MS  700     /* an SG90 sweeps 60 degrees in ~0.1 s; 0.7 s covers a full sweep and a slow servo */

enum { S_IDLE, S_MOVE, S_PRESS, S_HOLD, S_RETURN, S_SETTLE };
static int st = S_IDLE;
static uint32_t until = 0, last = 0, restUs = 0, holdMs = 0, rate = 0;   /* rate: us of pulse a second, 0 = at once */
static int32_t cur = 0, target = 0;                                      /* the pulse now, and where it is going */
static uint slice, chan;

static uint32_t now(void) { return to_ms_since_boot(get_absolute_time()); }
static void pulse(uint32_t us) { pwm_set_chan_level(slice, chan, us); pwm_set_enabled(slice, us != 0); if (!us) gpio_put(PIN_SERVO, 0); }
static bool okUs(uint32_t us) { return us >= 500 && us <= 2500; }
static bool okRate(uint32_t r) { return r == 0 || (r >= 20 && r <= 20000); }

void servo_init(void) {
    gpio_set_function(PIN_SERVO, GPIO_FUNC_PWM);
    slice = pwm_gpio_to_slice_num(PIN_SERVO); chan = pwm_gpio_to_channel(PIN_SERVO);
    pwm_config c = pwm_get_default_config();
    pwm_config_set_clkdiv(&c, (float)clock_get_hz(clk_sys) / 1000000.0f);   /* 1 MHz: a level is microseconds */
    pwm_config_set_wrap(&c, 19999);                                           /* 20 ms */
    pwm_init(slice, &c, false);
    pwm_set_chan_level(slice, chan, 0);
}

bool servo_busy(void) { return st != S_IDLE; }

/* Toward the target at the rate; true once there. A servo at rest has no known position (limp), so a glide starts where the
 * last move left it - or jumps to the first position it is given. */
static bool glide(void) {
    const uint32_t t = now(), dt = t - last; last = t;
    if (!rate || !cur) cur = target;
    else {
        const int32_t step = (int32_t)((rate * dt) / 1000) + 1, d = target - cur;
        cur = d > step ? cur + step : d < -step ? cur - step : target;
    }
    pulse((uint32_t)cur);
    return cur == target;
}

bool servo_move(uint32_t us) { return servo_move_at(us, 0); }
bool servo_move_at(uint32_t us, uint32_t r) {
    if (us == 0) { pulse(0); st = S_IDLE; return true; }
    if (!okUs(us) || !okRate(r)) return false;
    rate = r; target = (int32_t)us; last = now(); st = S_MOVE; glide();
    return true;
}

bool servo_press(uint32_t rest, uint32_t press, uint32_t hold) { return servo_press_at(rest, press, hold, 0); }
bool servo_press_at(uint32_t rest, uint32_t press, uint32_t hold, uint32_t r) {
    if (!okUs(rest) || !okUs(press) || hold < 50 || hold > 5000 || !okRate(r)) return false;
    restUs = rest; holdMs = hold; rate = r;
    if (r) { cur = (int32_t)rest; pulse(rest); }                  /* a glide starts from rest */
    target = (int32_t)press; last = now(); st = S_PRESS; glide();
    if (!r) { st = S_HOLD; until = now() + SERVO_SETTLE_MS / 2 + hold; }   /* at once: the travel there, then the hold */
    return true;
}

void servo_task(void) {
    if (st == S_IDLE) return;
    if (st == S_MOVE || st == S_PRESS || st == S_RETURN) {
        if (!glide()) return;
        if (st == S_PRESS) { st = S_HOLD; until = now() + holdMs; return; }
        st = S_SETTLE; until = now() + (rate ? 300 : SERVO_SETTLE_MS); return;
    }
    if ((int32_t)(now() - until) < 0) return;
    if (st == S_HOLD) { target = (int32_t)restUs; last = now(); st = S_RETURN; glide(); if (!rate) { st = S_SETTLE; until = now() + SERVO_SETTLE_MS; } return; }
    pulse(0); st = S_IDLE;                                         /* settled: limp */
}

int servo_command(const char *l, char *out, int outLen) {
    if (l[0] == 'V' && l[1] == ' ') {
        char *e; const uint32_t us = (uint32_t)strtoul(l + 2, &e, 10), r = (uint32_t)strtoul(e, NULL, 10);
        snprintf(out, outLen, servo_move_at(us, r) ? "OK" : "ERR V <pulse 500-2500, or 0> [speed 20-20000 us/s]"); return 1;
    }
    if (l[0] == 'R' && l[1] == ' ') {
        char *e; const uint32_t a = (uint32_t)strtoul(l + 2, &e, 10), p = (uint32_t)strtoul(e, &e, 10), h = (uint32_t)strtoul(e, &e, 10), r = (uint32_t)strtoul(e, NULL, 10);
        snprintf(out, outLen, servo_press_at(a, p, h, r) ? "OK" : "ERR R <rest 500-2500> <press 500-2500> <hold 50-5000 ms> [speed 20-20000 us/s]"); return 1;
    }
    if (l[0] == 'K' && l[1] == 0) { snprintf(out, outLen, servo_busy() ? "servo busy" : "servo idle"); return 1; }
    return 0;
}
