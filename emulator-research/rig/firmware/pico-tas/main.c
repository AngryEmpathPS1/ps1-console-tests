/*
 * pico-tas/main.c - A CONSOLE MOVIE PLAYED INTO A REAL PLAYSTATION (2026-10-02). A Raspberry Pi Pico (RP2040) or
 * Pico 2 (RP2350) on the controller port, through a cut extension cable, answering every controller read from a
 * console movie made in this emulator (its "For a console" reads), as the controller that recorded it did.
 *
 * WIRING (the console port's pins, psx-spx "Pinouts - Controller Ports and Memory-Card Ports"; pico-tas/README.md):
 *   plug pin 1 DAT  -> GP6   (open-drain: pulled low or let go, never driven high - the line is shared)
 *   plug pin 2 CMD  -> GP2
 *   plug pin 4 GND  -> GND
 *   plug pin 6 /SEL -> GP4   (port 1's /JOY1; a second plug's pin 6 -> GP5 plays port 2)
 *   plug pin 7 CLK  -> GP3
 *   plug pin 9 /ACK -> GP7   (open-drain, as DAT)
 *   plug pin 5 +3.5V -> 10 kohm -> GP8   (optional: the movie starts over when the console is switched on)
 *   pins 3 (+7.5V) and 8 (/IRQ10): not connected. The Pico is powered from its own USB, not from the console.
 * The console's lines are 3.5 V; the RP2040's pins take up to IOVDD + 0.3 V (3.6 V), the RP2350's are 5 V tolerant
 * while powered - power the Pico BEFORE the console.
 *
 * THE MOVIE is a separate flash image at MOVIE_ADDR (tools/picomovie.js writes it as a UF2 to drag onto the Pico):
 * per port a pad kind, its reads, and the packets its ANALOG button is pressed before.
 *
 * Core 1 answers the console: the PIO shifts the bits (psxpad.pio), and for each byte received the controller logic
 * (padcore.c, the emulator's rules - tools/picotest.js holds them to the emulator) says what it does and gives the
 * next answer, which goes into the PIO before the acknowledge. /ACK is pulsed at the place padcore.c gives the byte
 * (pad_ack_place: the emulator's, per pad - see ack_pulse) for ACK_PULSE_US (SIO_ACK_PULSE 96: 2.8 us at
 * 33.8688 MHz). It once was a fixed ACK_DELAY_US 15 after the byte: SIO_ACK_DELAY 500 cycles after the byte's last
 * clock edge, fitted to four consoles' SIO0 polls - was 338, the figure this player was built to. t0 is when core 1 sees the byte, within a microsecond of that edge.
 * The player had kept the old 10 us, every read ~4.8 us an acknowledge sooner
 * than the movie was recorded with. When the console lets a port go (/SEL rises) its state machine starts over and the pad's packet
 * ends. Core 0 keeps the LED: slow blink waiting for the first read, on while the movie plays, fast blink when it has
 * run out (the pad then holds nothing pressed), very fast with no movie in flash.
 *
 * ON A PICO 2 W (PSX_WIFI, 2026-11-06) the movie can also come over WiFi (tasnet.c, tasup.c, tools/picotasup.js): core 0 serves
 * the network and a USB settings port between movies and leaves the radio alone while one plays; the board's own LED shows the
 * network. The other boards' player is unchanged.
 */
#include "pico/stdlib.h"
#include "pico/multicore.h"
#include "hardware/pio.h"
#include "hardware/gpio.h"
#include "hardware/sync.h"
#include "padcore.h"
#include "servo.h"
#include "psxpad.pio.h"
#if PSX_WIFI
#include "pico/flash.h"
#include "tasnet.h"
#endif

#define PIN_CMD 2
#define PIN_CLK 3
#define PIN_SEL1 4
#define PIN_SEL2 5
#define PIN_DAT 6
#define PIN_ACK 7
#define PIN_POWER 8
/* A SECOND CONSOLE ON ITS OWN PLUG (2026-12-02), the Pico 2 W player only:
 * its own lines on the other edge, nothing shared with the plug above but GND. Board pins 24-29 and 22, counted from the USB end of
 * that edge as 17th (CMD), 16th (CLK), 15th (/SEL), 14th (DAT), 13th (GND), 12th (/ACK) and 19th (+3.5 V through 10 kohm). CLK is
 * CMD + 1, as the PIO program needs. All are 5 V tolerant (GP26-28 are not, and RUN, pin 30, is left alone). It plays no movie: it
 * holds nothing pressed, but for a press asked for over USB ("X2"). Port 2 of the first console (GP5) is unchanged. */
#define PIN_POWER_B 17
#define PIN_CMD_B 18
#define PIN_SEL_B 20
#define PIN_DAT_B 21
#define PIN_ACK_B 22
#if PSX_WIFI
#define NPORT 3
#else
#define NPORT 2
#endif
static const uint cmdPin[3] = { PIN_CMD, PIN_CMD, PIN_CMD_B }, selPin[3] = { PIN_SEL1, PIN_SEL2, PIN_SEL_B },
                  datPin[3] = { PIN_DAT, PIN_DAT, PIN_DAT_B }, ackPin[3] = { PIN_ACK, PIN_ACK, PIN_ACK_B };
/* A Pico W / Pico 2 W has no LED of its own on a pin: it hangs off the wireless chip, whose lines are GP23-25 and GP29, so
 * this firmware leaves those alone and shows its state on an external LED (with a 330-1k ohm resistor to GND) on GP15
 * (2026-10-17: our board is a Pico 2 W). The player works the same without it. */
#if !defined(PICO_DEFAULT_LED_PIN) && defined(CYW43_WL_GPIO_LED_PIN)
#define PICO_DEFAULT_LED_PIN 15
#endif
#ifndef PICO_DEFAULT_LED_PIN
#define PICO_DEFAULT_LED_PIN 25
#endif
#define ACK_PULSE_US 3

/* 256 KB into flash: the player is far smaller. The Pico 2 W's WiFi player is not (~380 KB with the radio's own firmware in it,
 * 2026-11-06): its movie is 1 MB in (to 2.5 MB; the kept network is at 3.75 MB) - picomovie.js's board pico2w, tasnet.c's, and
 * tools/picotest.js checks each built player ends before its movie. */
#if PSX_WIFI
#define MOVIE_OFFSET 0x100000u
#else
#define MOVIE_OFFSET 0x40000u
#endif
#define MOVIE_ADDR ((const uint8_t *)(XIP_BASE + MOVIE_OFFSET))

/* The movie image (tools/picomovie.js): little-endian. */
typedef struct {
  char magic[8];                                 /* "PSXTASPK" */
  uint32_t version, headerBytes;                 /* 2 (the ANALOG presses), 40h */
  uint8_t kind[2], entry[2];
  uint32_t reads[2], offset[2];
  uint32_t dataCrc;
  uint32_t presses[2], pressOffset[2];           /* each port's ANALOG presses: packet numbers, u32, word-aligned */
} movie_header_t;

static PIO pio = pio0;
static uint sm[3];
static uint progOffset;
static pad_t pad[3];                             /* the first console's ports 1 and 2, and (Pico 2 W) the second console's port */
static volatile int movieOk;
static volatile uint32_t restartRequest;         /* set by core 0, done by core 1: bit 0 the first console (power, a new movie), bit 1 the second */
/* THE READ LOG (2026-11-07): every read the movie answers, its microseconds since the console's power-on edge (port 2's with the
 * top bit set) - a console's own timing, boot by boot: when the game first reads the pad, how long each load holds the reads
 * back. Cleared at the power-on edge, kept through the power-off, so it can be
 * fetched between movies (tasnet.c, TCP 3341; tools/picoreadlog.js). 32,768 reads: nine minutes of one read a frame. */
#define RLOG_N 32768
uint32_t rlog[RLOG_N];
volatile uint32_t rlogN, rlogLost;
static volatile uint32_t powerOnAt, rlogClear;
static volatile int core1Ready;                  /* core 1 has its PIO: the radio's driver may claim one now (PSX_WIFI) */

static uint32_t crc32(const uint8_t *d, uint32_t n) {
  uint32_t c = 0xFFFFFFFFu;
  for (uint32_t i = 0; i < n; i++) { c ^= d[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1))); }
  return ~c;
}

static void pads_from_movie(void) {
  const movie_header_t *h = (const movie_header_t *)MOVIE_ADDR;
  int ok = 1;
  for (int i = 0; i < 8; i++) if (h->magic[i] != "PSXTASPK"[i]) ok = 0;
  if (ok && (h->version != 2 || h->headerBytes < sizeof(movie_header_t))) ok = 0;
  uint32_t end = h->headerBytes;
  for (int s = 0; ok && s < 2; s++) {
    uint32_t e = h->offset[s] + h->reads[s] * h->entry[s], ep = h->pressOffset[s] + h->presses[s] * 4u;
    if (h->kind[s] > PAD_DUALSHOCK || e > 0x180000u || ep > 0x180000u || (h->pressOffset[s] & 3u)) ok = 0;
    if (e > end) end = e;
    if (ep > end) end = ep;
  }
  if (ok && crc32(MOVIE_ADDR + h->headerBytes, end - h->headerBytes) != h->dataCrc) ok = 0;
  for (int s = 0; s < 2; s++) {
    if (ok) pad_init(&pad[s], h->kind[s], MOVIE_ADDR + h->offset[s], h->reads[s], h->entry[s],
                     (const uint32_t *)(MOVIE_ADDR + h->pressOffset[s]), h->presses[s]);
    else pad_init(&pad[s], s == 0 ? PAD_DIGITAL : PAD_NONE, 0, 0, 2, 0, 0);   /* no movie: a controller holding nothing */
  }
  movieOk = ok;
}

/* The console let port s go (or it starts over): its state machine back to waiting, DAT let go, the pad's packet
 * over, and the next selection's first byte (the address) answered with the pad's FFh. */
static void port_restart(int s) {
  pio_sm_set_enabled(pio, sm[s], false);
  pio_sm_clear_fifos(pio, sm[s]);
  pio_sm_restart(pio, sm[s]);
  pio_sm_exec(pio, sm[s], pio_encode_jmp(progOffset + psxpad_offset_entry));
  pio_sm_set_pindirs_with_mask(pio, sm[s], 0, 1u << datPin[s]);
  pad_deselect(&pad[s]);
  pio_sm_put(pio, sm[s], (uint32_t)(uint8_t)~pad_peek(&pad[s]));
  pio_sm_set_enabled(pio, sm[s], true);
}

static void sel_irq(uint gpio, uint32_t events) {
  if (events & GPIO_IRQ_EDGE_RISE) port_restart(gpio == PIN_SEL1 ? 0 : gpio == PIN_SEL2 ? 1 : 2);
}

static void port_init(int s) {
  sm[s] = pio_claim_unused_sm(pio, true);
  pio_sm_config c = psxpad_program_get_default_config(progOffset);
  sm_config_set_in_pins(&c, cmdPin[s]);
  sm_config_set_jmp_pin(&c, selPin[s]);
  sm_config_set_out_pins(&c, datPin[s], 1);
  sm_config_set_set_pins(&c, datPin[s], 1);
  sm_config_set_in_shift(&c, true, true, 8);    /* shift right, autopush at 8 */
  sm_config_set_out_shift(&c, true, true, 8);   /* shift right, autopull at 8 */
  pio_sm_init(pio, sm[s], progOffset, &c);
  pio_sm_set_pins_with_mask(pio, sm[s], 0, 1u << datPin[s]);
  port_restart(s);
}

/* /ACK at the place padcore.c gave the byte, in console CPU cycles. A digital pad's counts from the byte's last edge (pad_ack_edge),
 * which is what the Pico sees (t0). A DualShock's counts from the console's write, which it does not: between the two are the
 * byte's 1,088 cycles and the write's wait for the baud clock's bit edge, 0-135 (SIO_BIT_PHASE), which only the console knows,
 * so it waits the place less ACK_LAT_MEAN, that wait's mean - within 68 cycles (2 us) of the console's place. In microseconds at
 * 33.8688 MHz, rounded (the timer's 1 us: 34 cycles). KNOWN-OPEN: a DualShock really acks on its own ticks from its last /ACK
 * (hwtests/pad-ack-gap) - a rule the Pico could keep exactly, once the emulator has it. */
#define ACK_LAT_MEAN 68
static void ack_pulse(uint pin, uint32_t t0, uint32_t place, uint8_t edge) {
  const uint32_t c = edge ? place : place > ACK_LAT_MEAN ? place - ACK_LAT_MEAN : 0;
  const uint32_t us = (c * 1000u + 16934u) / 33869u;
  while (time_us_32() - t0 < us) tight_loop_contents();
  gpio_set_dir(pin, GPIO_OUT);                  /* pulls low: its level is 0 */
  uint32_t t1 = time_us_32();
  while (time_us_32() - t1 < ACK_PULSE_US) tight_loop_contents();
  gpio_set_dir(pin, GPIO_IN);                   /* let go */
}

static void core1_main(void) {
#if PSX_WIFI
  flash_safe_execute_core_init();                /* core 0 writes an uploaded movie: this core waits in RAM for each sector */
#endif
  progOffset = pio_add_program(pio, &psxpad_program);
  pio_gpio_init(pio, PIN_DAT);
  gpio_disable_pulls(PIN_DAT);
#if NPORT > 2
  pio_gpio_init(pio, PIN_DAT_B);
  gpio_disable_pulls(PIN_DAT_B);
#endif
  port_init(0);
  port_init(1);
  gpio_set_irq_enabled_with_callback(PIN_SEL1, GPIO_IRQ_EDGE_RISE, true, sel_irq);
  gpio_set_irq_enabled(PIN_SEL2, GPIO_IRQ_EDGE_RISE, true);
#if NPORT > 2
  port_init(2);
  gpio_set_irq_enabled(PIN_SEL_B, GPIO_IRQ_EDGE_RISE, true);
#endif
  core1Ready = 1;
  for (;;) {
    if (restartRequest) {
      uint32_t st = save_and_disable_interrupts();
      const uint32_t req = restartRequest;
      restartRequest = 0;
      if (req & 1u) {
        pads_from_movie();
        port_restart(0); port_restart(1);
        if (rlogClear) { rlogN = 0; rlogLost = 0; rlogClear = 0; }
      }
#if NPORT > 2
      if (req & 2u) { pad_init(&pad[2], PAD_DIGITAL, 0, 0, 2, 0, 0); port_restart(2); }   /* the second console: no movie, nothing pressed */
#endif
      restore_interrupts(st);
    }
    for (int s = 0; s < NPORT; s++) {
      if (pio_sm_is_rx_fifo_empty(pio, sm[s])) continue;
      uint32_t t0 = time_us_32();
      uint32_t st = save_and_disable_interrupts();
      uint8_t in = (uint8_t)(pio_sm_get(pio, sm[s]) >> 24), ack = 0;
      const uint32_t was = pad[s].next;
      pad_take(&pad[s], in, &ack);
      const uint32_t place = ack ? pad_ack_place(&pad[s]) : 0;
      const uint8_t edge = pad_ack_edge(&pad[s]);
      if (s < 2 && pad[s].next != was) { if (rlogN < RLOG_N) rlog[rlogN++] = ((t0 - powerOnAt) & 0x7FFFFFFFu) | ((uint32_t)s << 31); else rlogLost++; }
      pio_sm_put(pio, sm[s], (uint32_t)(uint8_t)~pad_peek(&pad[s]));
      restore_interrupts(st);
      if (ack) ack_pulse(ackPin[s], t0, place, edge);
    }
  }
}

/* A movie playing: its first read taken and its reads not all used (the LED's "on"). */
static int playing(void) {
  return movieOk && (pad[0].next || pad[1].next) && (pad[0].next < pad[0].reads || pad[1].next < pad[1].reads);
}

#if PSX_WIFI
void tasnet_movie_changed(void) { restartRequest |= 1u; }
/* A press on demand ('X' / 'X2' over USB, tasnet.c): the buttons in mask held for that many controller reads, then let go. Console 1
 * is the first plug's port 1, refused while a movie plays so it can't land inside one; console 2 is the second plug, which plays no
 * movie. 1 = taken, 0 = refused. */
int tas_press(int console, uint16_t mask, uint32_t reads) {
  pad_t *p = console == 2 ? &pad[2] : &pad[0];
  if (console != 2 && playing()) return 0;
  p->forceReads = 0;
  p->forceLow = mask;
  p->forceReads = reads;
  return 1;
}
int tas_movie_loaded(void) { return movieOk; }
#endif

/* The console's power on GP8 (pin 5's 3.5 V through 10 kohm, the pad's pull-down for off). ON AN RP2350 (Pico 2 / 2 W) A PIN
 * PULLED DOWN INSIDE STAYS HIGH once driven high and let go: erratum RP2350-E9, the input buffer's leakage holds the pad near
 * 2.2 V, above what the internal pull-down can drag down. MEASURED on our Pico 2 W (2026-11-07): the console switched off
 * mid-movie and the player never saw it - no falling edge, so no rising one at the next power-on either. The input is
 * enabled only for the read (the erratum's own workaround: with the buffer off the pull-down takes the pad low) - and on the
 * same board, the same night, switching off went back to waiting and switching on started the movie again. Two reads
 * alike in a row (25 ms apart) make a change, so a glitch is not a power edge. */
static int powerOf(uint pin) {
#if PICO_RP2350
  gpio_set_input_enabled(pin, true);
  busy_wait_us(20);
  const int v = gpio_get(pin);
  gpio_set_input_enabled(pin, false);
  return v;
#else
  return gpio_get(pin);
#endif
}
static int powerNow(void) { return powerOf(PIN_POWER); }

int main(void) {
  gpio_init(PICO_DEFAULT_LED_PIN); gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
  const uint inputs[4] = { PIN_CMD, PIN_CLK, PIN_SEL1, PIN_SEL2 };
  for (int i = 0; i < 4; i++) { gpio_init(inputs[i]); gpio_set_dir(inputs[i], GPIO_IN); gpio_pull_up(inputs[i]); }
  gpio_init(PIN_ACK); gpio_disable_pulls(PIN_ACK); gpio_put(PIN_ACK, 0); gpio_set_dir(PIN_ACK, GPIO_IN);
  gpio_init(PIN_POWER); gpio_set_dir(PIN_POWER, GPIO_IN); gpio_pull_down(PIN_POWER);
#if PICO_RP2350
  gpio_set_input_enabled(PIN_POWER, false);      /* read only for an instant: powerNow() (RP2350-E9) */
#endif
#if NPORT > 2
  { const uint inB[2] = { PIN_CMD_B, PIN_SEL_B };   /* the second plug: CMD, CLK (CMD + 1) and /SEL as the first plug's */
    for (int i = 0; i < 2; i++) { gpio_init(inB[i]); gpio_set_dir(inB[i], GPIO_IN); gpio_pull_up(inB[i]); }
    gpio_init(PIN_CMD_B + 1); gpio_set_dir(PIN_CMD_B + 1, GPIO_IN); gpio_pull_up(PIN_CMD_B + 1);
    gpio_init(PIN_ACK_B); gpio_disable_pulls(PIN_ACK_B); gpio_put(PIN_ACK_B, 0); gpio_set_dir(PIN_ACK_B, GPIO_IN);
    gpio_init(PIN_POWER_B); gpio_set_dir(PIN_POWER_B, GPIO_IN); gpio_pull_down(PIN_POWER_B);
    gpio_set_input_enabled(PIN_POWER_B, false); }
#endif
  servo_init();                                  /* the RESET servo on GP16, limp (servo.c) */
  pads_from_movie();
#if NPORT > 2
  pad_init(&pad[2], PAD_DIGITAL, 0, 0, 2, 0, 0);  /* the second console's plug: no movie, nothing pressed */
#endif
  multicore_launch_core1(core1_main);
#if PSX_WIFI
  while (!core1Ready) tight_loop_contents();
  tasnet_init();
#endif
  int powerWas = powerNow(), powerLast = powerWas;
#if NPORT > 2
  int powerWasB = powerOf(PIN_POWER_B), powerLastB = powerWasB;
#endif
  for (uint32_t tick = 0;; tick++) {
    const int seen = powerNow(), power = seen == powerLast ? seen : powerWas;   /* two reads alike: a change */
    powerLast = seen;
#if NPORT > 2
    { const int sb = powerOf(PIN_POWER_B), pb = sb == powerLastB ? sb : powerWasB;
      powerLastB = sb; if (pb != powerWasB) restartRequest |= 2u; powerWasB = pb; }   /* the second console on or off: its plug starts over */
#endif
    /* The console switched on: the movie from its first read. Switched off: nothing can be playing, so back to waiting -
     * the LED's slow blink, and (PSX_WIFI) the radio between movies again: a console switched off mid-movie had left it
     * "playing", the LED on and every upload refused until the console came on again (2026-11-07). */
    if (power && !powerWas) { powerOnAt = time_us_32(); rlogClear = 1; }   /* a new boot: its reads from now (the read log) */
    if (power != powerWas) restartRequest |= 1u;
    powerWas = power;
    int on;
    if (!movieOk) on = (tick / 1) & 1;                                          /* very fast: no movie */
    else if (pad[0].next == 0 && pad[1].next == 0) on = (tick / 20) & 1;          /* slow: waiting */
    else if (playing()) on = 1;                                                     /* playing */
    else on = (tick / 4) & 1;                                                     /* fast: the movie ran out */
    gpio_put(PICO_DEFAULT_LED_PIN, on);
    servo_task();
#if PSX_WIFI
    for (int i = 0; i < 25; i++) { tasnet_task(playing()); sleep_ms(1); }   /* USB and, between movies, the radio */
#else
    sleep_ms(25);
#endif
  }
}
