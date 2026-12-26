/* pico-dbcap/main_ts.c - THE DB-25 RECEIVER, COMPLETE (cart ROM v5, 2026-11-17: the firmware Pico 3 is flashed with ONCE). Everything main.c does (README "The DB-25 pipe"), and:
 *   AN EXTERNAL CLOCK  the PIO program dbcap_ts counts, between the ACK pulses, on the Pico's own crystal - one count per two state-machine cycles (13.3 ns at 150 MHz) - and pushes behind each
 *                      ACK's data word the count and the whole pin state; a DMA channel empties the FIFO into a ring (a train of back-to-back stores is one ACK every few hundred ns); the core
 *                      (dbcore.c dbcap_ack_ts3) turns the counts into time and a byte between frames in 0A0h-0DFh into the line "MARK <tag> <ns> [p=<probes>]" right behind it
 *   PROBES             GP11-GP22 (inputs, pulled down) are read with every ACK: other console signals against the cart's marks; 'P' puts p=<12 bits hex> on the MARK lines
 *   PC -> CONSOLE      the console ASKS (a 3-byte request between frames); this firmware then holds STB low ~30 us ("I heard") and presents the bytes the host queued, one at a time: GP0-GP7 driven and
 *                      STB high, the console reads 1F060000h and writes 1F060008h (the ACK), STB low and the lines let go AT ONCE. The data lines are OUTPUTS only for that byte and only when the
 *                      console asked: until then they are inputs, as they have always been. THE HARDWARE MUST HAVE THE 1 kOhm SERIES RESISTORS IN EVERY LINE (README "Wiring") - the console's own write
 *                      drives the same lines for the ACK, and the resistors are what keep the two from fighting.
 *   RESET              'R': GP10 low for 100 ms, then an input with no pull. NEVER driven high. (Wiring, wanted here: GP10 through a 1N4148, cathode toward the Pico, to the console's /RESET.)
 * THE STATE OF THIS FIRMWARE: built for both boards; the core's parts (marks, the unwrap, the request parser, the feed states) are tested as WebAssembly through the cart in the emulator
 * (tools/dbcaptest.js: the boot command, an uploaded program, a refused one, the CLOCK mode). The PIO programs, the DMA ring, the pin driving and the RESET have NOT been run on a Pico -
 * main.c, the firmware that has met the console, is unchanged but for 'R'. Pins: GP0-GP7 data, GP8 ACK (input), GP9 STB (output), GP10 RESET, GP11-GP22 probes.
 * One-byte commands over USB: '0' / '1' STB mode, 's' / 'S' the data sample (1 by default), '?' status, 'R' reset, 'C' clear the queue, 'P' probes on / off, and 'Q' <len16 LE> <bytes>: queue bytes.
 * BUILT A SECOND TIME WITH -DLISTEN_ONLY (pico_dbcap_ro_<board>.uf2, 2026-11-17, until the series resistors are in): the same capture, clock, marks and probes, and the only pin it drives is GP9
 * (STB) - no feed, no Q / C / R, the core told dbcap_set_listen_only(1), and the pads' output-disable bit set on every other pad of GP0-GP22. README "Which UF2"; tools/dbcapbuild.js --verify-ro. */
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/structs/pads_bank0.h"
#include "hardware/structs/sio.h"
#include "dbcore.h"
#include "dbcap.pio.h"

#define PIN_D0 0
#define PIN_ACK 8
#define PIN_STB 9
#ifndef LISTEN_ONLY
#define PIN_RESET 10
#endif
#define DATA_MASK 0xFFu
#define RING_WORDS 4096u                /* 16 KB: 1,365 ACKs of three words; the main loop empties it every few microseconds */
#define OVERHEAD_UNITS 7u               /* the 14 state-machine cycles the PIO program spends sampling and pushing (dbcap.pio): 7 units of two cycles. A derivation: the first console run calibrates it */
static uint32_t ring[RING_WORDS] __attribute__((aligned(RING_WORDS * 4)));

static uint32_t rd;
static int dmach;
static uint32_t last_rx;

/* the ACKs the DMA has delivered: triples (data samples, count, pins) */
static void drain_ring(void) {
    for (;;) {
        const uint32_t wr = (uint32_t)((dma_hw->ch[dmach].write_addr - (uint32_t)(uintptr_t)ring) >> 2) & (RING_WORDS - 1);
        if (((wr - rd) & (RING_WORDS - 1)) < 3) break;
        const uint32_t w = ring[rd] & 0xFFFF, ts = ring[(rd + 1) & (RING_WORDS - 1)], pins = ring[(rd + 2) & (RING_WORDS - 1)];
        rd = (rd + 3) & (RING_WORDS - 1);
        dbcap_ack_ts3(w >> 8, w & 0xFF, ts, pins);
        last_rx = to_ms_since_boot(get_absolute_time());
    }
}

#ifndef LISTEN_ONLY
/* the host's 'Q': <len16 LE> <bytes>, streamed into the queue as it has room (the USB side backs up while it does not) */
static uint32_t q_state, q_left, q_len_lo;
static void pump_usb_queue(void) {
    while (q_state && dbcap_txq_space()) {
        const int ch = getchar_timeout_us(0);
        if (ch < 0) return;
        if (q_state == 1) { q_len_lo = (uint32_t)ch; q_state = 2; }
        else if (q_state == 2) { q_left = q_len_lo | ((uint32_t)ch << 8); q_state = q_left ? 3 : 0; }
        else { const uint8_t b = (uint8_t)ch; dbcap_txq_push(&b, 1); if (--q_left == 0) q_state = 0; }
    }
}

/* answer one request: STB low (I heard), then the byte after byte of the queue. Gives up after 20 ms without progress (the console waits 60 ms or more). */
static void feed_run(void) {
    gpio_put(PIN_STB, 0);
    busy_wait_us(30);
    absolute_time_t t0 = get_absolute_time();
    while (dbcap_feed_state()) {
        pump_usb_queue();
        if (!dbcap_feed_present()) {
            drain_ring();
            if (absolute_time_diff_us(t0, get_absolute_time()) > 20000) { dbcap_feed_abort(); break; }
            continue;
        }
        gpio_put_masked(DATA_MASK, dbcap_data());
        gpio_set_dir_out_masked(DATA_MASK);
        gpio_put(PIN_STB, 1);
        int taken = 0;
        for (uint32_t spin = 0; spin < 3000000; spin++) if (gpio_get(PIN_ACK)) { taken = 1; break; }
        gpio_put(PIN_STB, 0);
        gpio_set_dir_in_masked(DATA_MASK);                 /* let go of the lines at once: the console's own write is driving them for the ACK */
        if (!taken) { dbcap_feed_abort(); break; }
        dbcap_feed_done();
        for (uint32_t spin = 0; spin < 3000000 && gpio_get(PIN_ACK); spin++) {}   /* the pulse is over before the next byte is put up */
        drain_ring();                                      /* their words come through the FIFO: the core drops them as the console's ACKs of PC bytes */
        t0 = get_absolute_time();
    }
}
#endif   /* !LISTEN_ONLY */

int main(void) {
    stdio_init_all();
    gpio_init(PIN_STB); gpio_set_dir(PIN_STB, GPIO_OUT); gpio_put(PIN_STB, 0);
    PIO pio = pio0;
    const uint sm = pio_claim_unused_sm(pio, true);
    const uint off = pio_add_program(pio, &dbcap_ts_program);
    pio_sm_config c = dbcap_ts_program_get_default_config(off);
    sm_config_set_in_pins(&c, PIN_D0);
    sm_config_set_jmp_pin(&c, PIN_ACK);
    sm_config_set_in_shift(&c, false, true, 16);        /* shift left, autopush every 16 bits: sample 0 in the high byte, sample 1 the low (as main.c); the count and the pins are explicit pushes */
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
    for (int i = 0; i < 9; i++) { gpio_init(PIN_D0 + i); gpio_set_dir(PIN_D0 + i, GPIO_IN); gpio_pull_down(PIN_D0 + i); }   /* SIO function: the PIO reads the pad whatever the function, and the feed drives GP0-GP7 through SIO */
    for (int i = 11; i <= 22; i++) { gpio_init(i); gpio_set_dir(i, GPIO_IN); gpio_pull_down(i); }     /* the probes */
#ifndef LISTEN_ONLY
    gpio_init(PIN_RESET); gpio_set_dir(PIN_RESET, GPIO_IN); gpio_disable_pulls(PIN_RESET);           /* released, never high */
#endif
    pio_sm_init(pio, sm, off, &c);
    pio_sm_set_consecutive_pindirs(pio, sm, PIN_D0, 9, false);
    dmach = dma_claim_unused_channel(true);
    dma_channel_config dc = dma_channel_get_default_config(dmach);
    channel_config_set_transfer_data_size(&dc, DMA_SIZE_32);
    channel_config_set_read_increment(&dc, false);
    channel_config_set_write_increment(&dc, true);
    channel_config_set_dreq(&dc, pio_get_dreq(pio, sm, false));
    channel_config_set_ring(&dc, true, 14);             /* the write address wraps inside the 16 KB ring */
    dma_channel_configure(dmach, &dc, ring, &pio->rxf[sm], 0x0FFFFFFFu, true);
    pio_sm_set_enabled(pio, sm, true);
    uint32_t mode = 0, sample = 1, probes = 0;          /* sample 1: our logs (sample 0 read 1 of 5 frames good, sample 1 5 of 5) */
    dbcap_init(mode, sample);
#ifdef LISTEN_ONLY
    /* THE LISTEN-ONLY BUILD (pico_dbcap_ro_<board>.uf2; 2026-11-17, until the series resistors are in). The Pico drives ONE pin, GP9 (STB), as the proven firmware always did; no feed code, no
     * 'Q' / 'C' / 'R', no GP10, and the core never starts a feed (a request is a stream byte). On top of the code, the PAD: the output-disable bit on GP0-GP8 and the probes GP10-GP22, set after the last
     * gpio_set_function (which clears it) - whatever the SIO or the PIO says, those pads stay high-Z. The status line reads it back: od=7ffdff, oe=000200, padoe=000000 is this build; tools/dbcapbuild.js --verify-ro. */
    dbcap_set_listen_only(1);
    for (uint i = 0; i <= 22; i++) if (i != PIN_STB) hw_set_bits(&pads_bank0_hw->io[i], PADS_BANK0_GPIO0_OD_BITS);
#endif
    /* one count = two state-machine cycles; the PIO clock is the system clock (the default divider 1) */
    dbcap_set_clock((uint32_t)(2000000000000ull / (uint64_t)clock_get_hz(clk_sys)), OVERHEAD_UNITS);
    uint32_t last_status = 0, last_stb = 2;
    uint8_t buf[256];
    for (;;) {
        drain_ring();
#ifndef LISTEN_ONLY
        if (dbcap_feed_state()) feed_run();
#endif
        const uint32_t stb = dbcap_stb();
        if (stb != last_stb) { gpio_put(PIN_STB, stb); last_stb = stb; }
        if (mode == 1 && !stb) { busy_wait_us(5); dbcap_rearm(); }
        const uint32_t n = dbcap_pop(buf, sizeof buf);
        if (n) stdio_put_string((const char *)buf, (int)n, false, false);
#ifdef LISTEN_ONLY
        const int chr = getchar_timeout_us(0);
#else
        pump_usb_queue();
        const int chr = q_state ? -1 : getchar_timeout_us(0);
#endif
        if (chr == '0' || chr == '1') { mode = (uint32_t)(chr - '0'); dbcap_init(mode, sample); last_stb = 2; }
        else if (chr == 's' || chr == 'S') { sample = chr == 'S'; dbcap_init(mode, sample); last_stb = 2; }
        else if (chr == 'P') { probes ^= 1; dbcap_set_probe(probes); }
#ifndef LISTEN_ONLY
        else if (chr == 'C') { dbcap_txq_clear(); }
        else if (chr == 'Q') { q_state = 1; }
        else if (chr == 'R') {                                   /* the console's /RESET: low for 100 ms, then let go - never driven high */
            gpio_put(PIN_RESET, 0); gpio_set_dir(PIN_RESET, GPIO_OUT);
            busy_wait_ms(100);
            gpio_set_dir(PIN_RESET, GPIO_IN); gpio_disable_pulls(PIN_RESET);
            printf("\nRESET 100ms\n");
        }
#endif
        const uint32_t now = to_ms_since_boot(get_absolute_time());
        if (chr == '?' || (now - last_status > 1000 && now - last_rx > 2000 && dbcap_stat(DB_STAT_FILL) == 0)) {
            last_status = now;
            uint32_t od = 0;
            for (uint i = 0; i < 23; i++) if (pads_bank0_hw->io[i] & PADS_BANK0_GPIO0_OD_BITS) od |= 1u << i;
#ifdef LISTEN_ONLY
            const unsigned ro = 1;
#else
            const unsigned ro = 0;
#endif
            printf("DBCAP bytes=%u frames=%u ok=%u bad=%u held=%u diff=%u stage=%u mode=%u sample=%u ts=1 txq=%u probe=%u listen=%u od=%06x oe=%06x padoe=%06x\n", (unsigned)dbcap_stat(DB_STAT_BYTES), (unsigned)dbcap_stat(DB_STAT_FRAMES),
                   (unsigned)dbcap_stat(DB_STAT_OK), (unsigned)dbcap_stat(DB_STAT_BAD), (unsigned)dbcap_stat(DB_STAT_HELD), (unsigned)dbcap_stat(DB_STAT_DIFF),
                   (unsigned)dbcap_stat(DB_STAT_LASTSTAGE), (unsigned)mode, (unsigned)sample, (unsigned)dbcap_txq_fill(), (unsigned)probes, ro, (unsigned)od, (unsigned)(sio_hw->gpio_oe & 0x7FFFFF), (unsigned)(pio0->dbg_padoe & 0x7FFFFF));
        }
    }
}
