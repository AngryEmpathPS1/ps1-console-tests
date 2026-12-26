/*
 * pico-sync - "Pico B" of the AV rig (2026-11-08): when each of eight consoles starts a field, when a flash shows on each, and
 * when the rig's audio reaches each 65,536th frame - all on one microsecond clock.
 *
 * WHY. The rig puts eight consoles beside the emulator at once: two pictures on the capture cards and one console's audio on the
 * PCM1808 (pico-audio, "Pico A"). What ties them together is time. Every console's VSync (an LM1881 sync separator on its video
 * out) and a flash detector (an LM393 comparing its averaged picture level with a threshold) come here as edges, and Pico A's
 * SYNC line turns over every 65,536 audio frames (pico-audio/pcm1808.pio pcm1808_sync), so a field, a white frame a test program
 * puts up and an audio sample are moments on this Pico's clock. NOTHING HERE HAS RUN ON HARDWARE: built, and its record logic
 * checked on the PC by hosttest.c, no more.
 *
 * WIRING (the rig's pages):
 *   GP2-GP9   <- VSync 1-8: each LM1881's pin 3 (composite vertical sync, 5 V, active low) through a 10k / 20k divider
 *   GP10-GP17 <- flash 1-8: each LM393 output (open collector) with a 10k pull-up to 3V3
 *   GP20      <- SYNC from Pico A's GP11 (3.3 V, both Picos' grounds joined)
 *   GP21      -> the threshold: PWM through 10k into 1 uF to ground, the node to every LM393's inverting input
 * Inputs only, but for GP21: nothing here can drive a console.
 *
 * HOW. Every input interrupts on both edges (a raw IO_IRQ_BANK0 handler above USB's priority, as pico-serial/relay.c does - measured
 * there at ~1 us from edge to stamp, 2026-11-08), the handler stamps time_us_32() first and puts 8-byte records (record.h) into a
 * ring, and the main loop sends them on the USB serial port. The PC end: tools/avrig.js through tools/syncbridge.ps1.
 *
 * COMMANDS, one byte: 'S' start recording (a START, the clock's high word and every level first), 'X' stop, 'I' a status line
 * ('PSXS key=value ...\n'), 'R' then one byte 0-255: the threshold's duty (0 = 0 V, 255 = 3.3 V), answered by a status line.
 */
#include <stdbool.h>
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pwm.h"
#include "hardware/sync.h"
#include "tusb.h"
#include "record.h"

#define PIN_VSYNC0  2           /* GP2-9 */
#define PIN_FLASH0  10          /* GP10-17 */
#define PIN_SYNC    20
#define PIN_THRESH  21
#define IRQ_PRIORITY 0x40       /* above the SDK default (0x80) USB runs at: relay.c's */
#define BOTH (GPIO_IRQ_EDGE_RISE | GPIO_IRQ_EDGE_FALL)

static recs_t recs;
static bool active = false, statusDue = false;
static uint8_t duty = 96;       /* ~1.24 V to start: between a black and a white field's averaged level, unterminated (README) */
static uint32_t highWord = 0;

static uint pinOf(unsigned input) { return input < 8 ? PIN_VSYNC0 + input : input < 16 ? PIN_FLASH0 + input - 8 : PIN_SYNC; }
static uint32_t inputMask(void) { uint32_t m = 0; for (unsigned i = 0; i < SYNC_INPUTS; i++) m |= 1u << pinOf(i); return m; }
static uint32_t levelsNow(void) {
    const uint32_t g = gpio_get_all(); uint32_t v = 0;
    for (unsigned i = 0; i < SYNC_INPUTS; i++) v |= ((g >> pinOf(i)) & 1u) << i;
    return v;
}

static void onEdge(void) {
    const uint32_t ts = time_us_32();
    for (unsigned i = 0; i < SYNC_INPUTS; i++) {
        const uint p = pinOf(i);
        const uint32_t ev = gpio_get_irq_event_mask(p) & BOTH;
        if (!ev) continue;
        gpio_acknowledge_irq(p, ev);
        if (active) recEdge(&recs, ts, i, ev, gpio_get(p));
    }
}

static void threshSet(uint8_t d) { duty = d; pwm_set_gpio_level(PIN_THRESH, d); }

static void start(void) {
    const uint32_t s = save_and_disable_interrupts();
    for (unsigned i = 0; i < SYNC_INPUTS; i++) gpio_acknowledge_irq(pinOf(i), BOTH);
    const uint64_t now = time_us_64();
    highWord = (uint32_t)(now >> 32);
    recStart(&recs, now, levelsNow(), duty);
    active = true;
    restore_interrupts(s);
}

static void sendStatus(void) {
    char s[256];
    const int n = snprintf(s, sizeof s, "PSXS ver=1 rec=%d levels=%05lx edges=%lu queued=%lu lost=%lu duty=%u time=%llu\n",
        active ? 1 : 0, (unsigned long)levelsNow(), (unsigned long)recs.edges, (unsigned long)(recs.head - recs.tail),
        (unsigned long)recs.lost, duty, (unsigned long long)time_us_64());
    tud_cdc_write(s, (uint32_t)n);
    tud_cdc_write_flush();
}

static bool threshPending = false;
static void commands(void) {
    while (tud_cdc_available()) {
        uint8_t c;
        if (tud_cdc_read(&c, 1) != 1) break;
        if (threshPending) { threshSet(c); threshPending = false; statusDue = true; }
        else if (c == 'S') start();
        else if (c == 'X') { active = false; statusDue = true; }
        else if (c == 'I') statusDue = true;
        else if (c == 'R') threshPending = true;
    }
}

/* DTR off: the port closed - stop, as pico-audio (TinyUSB's TX FIFO overwrites itself while DTR is off). */
void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts) { (void)itf; (void)rts; if (!dtr) active = false; }

/* The records waiting, as many as the USB side takes; the LOST and HIGH records the main loop owes, under the ring's lock. */
static void pump(void) {
    if (!active) { recs.tail = recs.head; return; }
    const uint32_t s = save_and_disable_interrupts();
    recFlushLost(&recs);
    const uint32_t hw = (uint32_t)(time_us_64() >> 32);
    if (hw != highWord) { highWord = hw; recPut(&recs, 5, hw, 0, 0); }
    restore_interrupts(s);
    bool wrote = false;
    while (recs.tail != recs.head && tud_cdc_write_available() >= 8) {
        tud_cdc_write(recs.ring[recs.tail % REC_RING], 8);
        recs.tail++; wrote = true;
    }
    if (wrote) tud_cdc_write_flush();
}

int main(void) {
#ifdef PICO_DEFAULT_LED_PIN
    gpio_init(PICO_DEFAULT_LED_PIN); gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
#endif
    for (unsigned i = 0; i < SYNC_INPUTS; i++) {
        const uint p = pinOf(i);
        gpio_init(p); gpio_set_dir(p, GPIO_IN);
        if (i >= 8 && i < 16) gpio_pull_up(p); else gpio_disable_pulls(p);   /* the flash inputs: the LM393 is open collector */
    }
    gpio_set_function(PIN_THRESH, GPIO_FUNC_PWM);
    const uint slice = pwm_gpio_to_slice_num(PIN_THRESH);
    pwm_config pc = pwm_get_default_config();
    pwm_config_set_wrap(&pc, 255);                 /* 8 bits: ~586 kHz at the RP2350's 150 MHz, far above the RC's 16 Hz */
    pwm_init(slice, &pc, true);
    threshSet(duty);

    gpio_add_raw_irq_handler_masked(inputMask(), onEdge);
    for (unsigned i = 0; i < SYNC_INPUTS; i++) { gpio_acknowledge_irq(pinOf(i), BOTH); gpio_set_irq_enabled(pinOf(i), BOTH, true); }
    irq_set_priority(IO_IRQ_BANK0, IRQ_PRIORITY);
    irq_set_enabled(IO_IRQ_BANK0, true);

    tusb_init();
    for (;;) {
        tud_task();
        commands();
        if (statusDue && tud_cdc_write_available() >= 256) { sendStatus(); statusDue = false; }
        pump();
#ifdef PICO_DEFAULT_LED_PIN
        gpio_put(PICO_DEFAULT_LED_PIN, active);
#endif
    }
}
