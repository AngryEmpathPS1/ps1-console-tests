/* pico-dbcap/main2.c - THE TWO-DB-25 RECEIVER (cart ROM v5, 2026-11-23: one Pico, two GameShark comms ports, "port 1" and "port 3" as they are numbered against the serial bridges).
 * It is main_ts.c's full firmware (feed, marks, probes, RESET; the 1 kOhm series resistors are IN) run for two DB-25s at once, each with its own PIO state machine, DMA ring, dbcore.c instance (dbcore_p2.c is the
 * same file with the names prefixed) and its own USB serial port: COM A is port 1, COM B is port 3, and every tool (dbcapread, dbsend, ...) works on either unchanged - the same one-byte commands:
 * '0' / '1' STB mode, 's' / 'S' sample, '?' status, 'R' reset (port 1 only), 'C' clear the queue, 'P' probes, 'Q' <len16 LE> <bytes> queue.
 * PINS (cartrom/README.md "Two DB-25s"):
 *   port 1  DATA0-7 GP0-GP7, ACK GP8, STB GP9, RESET GP10 (LEAVE IT EMPTY: the circuit once drawn for it is not safe, nobody has fitted it), probes GP11-GP15 (five: GP16-GP22 are port 3's)
 *   port 3  DATA0-6 GP16-GP22, DATA7 GP26, ACK GP27, STB GP28 (no RESET line: GP28 is used)
 * Port 3's data lines are not consecutive, so its state machine reads sixteen pins from GP16 (dbcap2.pio) and byte = (v & 7Fh) | ((v >> 10) & 1) << 7; the feed drives the same bits.
 * WHAT IS DIFFERENT FROM main_ts.c, and why:
 *   - the ACK of a fed byte is recognised by the ring advancing (the PIO saw it), not by a polling loop on the pin: a loop that also runs the other port's ring and the USB stack could miss a short pulse;
 *   - every wait inside a feed also drains the OTHER port's ring and runs the USB stack, so one port's upload never starves the other's capture or its serial port;
 *   - each ring is counted (ovr): the DMA overwrites silently when the main loop falls behind, so a drain that finds the ring nearly full counts one - the status line says which port lost bytes;
 *   - USB output is written only as much as the serial port can take now, and dropped (drop=) when no program has the port open, as stdio_usb does.
 * THE STATE OF THIS FIRMWARE: run on Pico 2 W boards since 2026-11-23, on the GameSharks of an SCPH-1000, 1001, 7001 and 7501 (port 1 and port 3).
 * The core is the one tools/dbcaptest.js tests (as WebAssembly), unchanged. The 'od=' pad audit of the listen-only build does not apply: this build drives GP0-7/GP16-22/GP26 for a fed byte, with the resistors in. */
#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "hardware/pio.h"
#include "hardware/dma.h"
#include "hardware/clocks.h"
#include "hardware/gpio.h"
#include "hardware/structs/sio.h"
#include "hardware/watchdog.h"
#include "hardware/exception.h"
#include "hardware/structs/pads_bank0.h"
#include "tusb.h"
#include "pico/bootrom.h"
#include "dbcore.h"
#include "dbcap.pio.h"
#include "dbcap2.pio.h"

/* the second instance of the core (dbcore_p2.c): the same prototypes under p2_ names */
void p2_dbcap_init(uint32_t, uint32_t); uint32_t p2_dbcap_stb(void); void p2_dbcap_rearm(void); uint32_t p2_dbcap_pop(uint8_t *, uint32_t);
void p2_dbcap_set_clock(uint32_t, uint32_t); void p2_dbcap_set_probe(uint32_t); void p2_dbcap_ack_ts3(uint32_t, uint32_t, uint32_t, uint32_t);
uint32_t p2_dbcap_txq_push(const uint8_t *, uint32_t); uint32_t p2_dbcap_txq_space(void); uint32_t p2_dbcap_txq_fill(void); void p2_dbcap_txq_clear(void);
uint32_t p2_dbcap_feed_state(void); uint32_t p2_dbcap_feed_present(void); uint32_t p2_dbcap_data(void); void p2_dbcap_feed_done(void); void p2_dbcap_feed_abort(void);
uint32_t p2_dbcap_stat(uint32_t); void p2_dbcap_set_listen_only(uint32_t);

typedef struct {
    void (*init)(uint32_t, uint32_t); uint32_t (*stb)(void); void (*rearm)(void); uint32_t (*pop)(uint8_t *, uint32_t);
    void (*set_clock)(uint32_t, uint32_t); void (*set_probe)(uint32_t); void (*ack_ts3)(uint32_t, uint32_t, uint32_t, uint32_t);
    uint32_t (*txq_push)(const uint8_t *, uint32_t); uint32_t (*txq_space)(void); uint32_t (*txq_fill)(void); void (*txq_clear)(void);
    uint32_t (*feed_state)(void); uint32_t (*feed_present)(void); uint32_t (*data)(void); void (*feed_done)(void); void (*feed_abort)(void);
    uint32_t (*stat)(uint32_t); void (*listen_only)(uint32_t);
} core_t;
static const core_t CORE_A = { dbcap_init, dbcap_stb, dbcap_rearm, dbcap_pop, dbcap_set_clock, dbcap_set_probe, dbcap_ack_ts3, dbcap_txq_push, dbcap_txq_space, dbcap_txq_fill, dbcap_txq_clear,
                               dbcap_feed_state, dbcap_feed_present, dbcap_data, dbcap_feed_done, dbcap_feed_abort, dbcap_stat, dbcap_set_listen_only };
static const core_t CORE_B = { p2_dbcap_init, p2_dbcap_stb, p2_dbcap_rearm, p2_dbcap_pop, p2_dbcap_set_clock, p2_dbcap_set_probe, p2_dbcap_ack_ts3, p2_dbcap_txq_push, p2_dbcap_txq_space, p2_dbcap_txq_fill, p2_dbcap_txq_clear,
                               p2_dbcap_feed_state, p2_dbcap_feed_present, p2_dbcap_data, p2_dbcap_feed_done, p2_dbcap_feed_abort, p2_dbcap_stat, p2_dbcap_set_listen_only };

/* the build id the status line carries (fw=), so a flash can be verified by reading it back: bump it with every behaviour change */
#ifdef LISTEN_ONLY
#define FW_ID "2p-feedfix18-ro"
#else
#define FW_ID "2p-feedfix18"
#endif
/* THE WATCHDOG (2026-11-23: the Pico hung five times after a soft-reset boot of the 1001, USB dead, both ports silent, only a replug brought it back; the cause is not known). A 3 s hardware watchdog is fed by the main loop, so a hang of ANY kind (a spin, a HardFault, the USB stack) reboots the Pico by itself and the host sees the ports come back; scratch[0] holds the last checkpoint passed (CP), scratch[1] counts the watchdog reboots since power-on, scratch[2] the checkpoint of the last one: the status line shows wd= and last= so the place it hung is on record. */
#define CP(x) (watchdog_hw->scratch[0] = (x))
#define OVERHEAD_UNITS 7u               /* as main_ts.c: the 14 state-machine cycles between the last count and the next (dbcap.pio); dbcap2.pio has the same instruction count */
#if PICO_RP2350
#define RING_BITS 15                    /* 32 KB rings, 2,730 ACKs of three words. THE DMA'S RING_SIZE FIELD IS FOUR BITS: 1-15 = 2^N bytes, 0 = NO WRAP - the first build used 16 (64 KB), which wrote 0: no wrap, the DMA ran on past the ring into the next ring, the core's state and the stack after the first lap (5,461 ACKs): the DB-25 mirror's damage at ~5,400 bytes, the garbage counters, the hangs (feedfix13's at=5462 found it, 2026-11-23) */
_Static_assert(RING_BITS >= 1 && RING_BITS <= 15, "the DMA ring size field is 4 bits");
#else
#define RING_BITS 14                    /* 16 KB: 1,365 ACKs, as main_ts.c */
#endif
#define RING_WORDS (1u << (RING_BITS - 2))
static uint32_t ring0[RING_WORDS] __attribute__((aligned(1u << RING_BITS)));
static uint32_t ring1[RING_WORDS] __attribute__((aligned(1u << RING_BITS)));

/* A host opening a serial port at 1200 baud (the Arduino touch: powershell / mode COMn BAUD=1200, or any terminal) reboots the Pico into its USB boot drive (RPI-RP2): a new UF2 is then a file copy, no BOOTSEL held. Only that baud does it. */
void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *lc) { (void)itf; if (lc->bit_rate == 1200) reset_usb_boot(0, 0); }

typedef struct {
    const core_t *k; uint8_t itf; uint8_t two;             /* two: port 3 (the 16-pin sample, the scattered data bits) */
    uint8_t ack_pin, stb_pin; int8_t reset_pin;
    uint32_t data_mask;                                    /* the pins the feed drives */
    PIO pio; uint sm; uint pio_off; int dmach; uint32_t *ring; uint32_t dly, d_state;   /* dly: the sample delay n; d_state: a D command waiting for its value byte */
    uint32_t rd, last_rx, ovr, drop, acks, misal, misal_at;   /* acks: triples processed; misal: words found out of step (port 1: a data word has its upper 16 bits clear), misal_at: the ack count at the first */
    uint32_t mode, sample, probes;
    uint32_t q_state, q_left, q_len_lo, q_t0;               /* q_t0: when the last byte of a Q (or the Q itself) came: a Q whose host went quiet is dropped */
    uint32_t last_status, last_stb;
    uint32_t tx_full_t0, txclr;                              /* the TX buffer found full (write_available 0) since tx_full_t0 (us); txclr: times it was cleared */
} port_t;
static port_t P[2] = {
    { .k = &CORE_A, .itf = 0, .two = 0, .ack_pin = 8,  .stb_pin = 9,  .reset_pin = 10, .data_mask = 0xFFu,                   .ring = ring0, .sample = 1 },
    { .k = &CORE_B, .itf = 1, .two = 1, .ack_pin = 27, .stb_pin = 28, .reset_pin = -1, .data_mask = (0x7Fu << 16) | (1u << 26), .ring = ring1, .sample = 1 },
};

/* port 3's byte <-> pins: DATA0-6 on GP16-GP22, DATA7 on GP26 */
static inline uint32_t dec2(uint32_t v) { return (v & 0x7Fu) | (((v >> 10) & 1u) << 7); }
static inline uint32_t enc(const port_t *p, uint32_t d) { return p->two ? (((d & 0x7Fu) << 16) | (((d >> 7) & 1u) << 26)) : (d & 0xFFu); }

static inline uint32_t ring_wr(const port_t *p) { return (uint32_t)((dma_hw->ch[p->dmach].write_addr - (uint32_t)(uintptr_t)p->ring) >> 2) & (RING_WORDS - 1); }

/* the ACKs the DMA has delivered: triples (data samples, count, pins) */
static void drain(port_t *p) {
    CP(0x40 + p->itf);
    uint32_t wr = ring_wr(p);
    if (((wr - p->rd) & (RING_WORDS - 1)) > RING_WORDS - 12) p->ovr++;   /* the ring is nearly full: the DMA is about to overwrite what has not been read */
    /* AT MOST 256 ACKs a call (2026-11-23, the Pico hung twice after a soft-reset boot of the 1001 whose stream turned to noise, port 1 first then both ports, USB dead, COM31 "access denied"): an ACK line that keeps toggling faster than the core can parse (the core takes ~0.2 us an ACK, the PIO can push one every 93 ns) kept this loop from ever finding the ring empty, so tud_task() never ran again and the host saw a dead device. The ring overflows instead (ovr counts it) and the loop goes on to the USB stack. */
    for (uint32_t budget = 256; budget; budget--) {
        wr = ring_wr(p);
        if (((wr - p->rd) & (RING_WORDS - 1)) < 3) break;
        if (!p->two && (p->ring[p->rd] >> 16)) {   /* THE TRIPLES ARE OUT OF STEP (2026-11-23: the DB-25 mirror breaks ~5,400 bytes into a boot and stays broken; its garbage is the pins and count words read as data). A port-1 data word has its upper 16 bits clear: skip one word and look again, count it, remember how many ACKs had gone by. */
            if (!p->misal++) p->misal_at = p->acks;
            p->rd = (p->rd + 1) & (RING_WORDS - 1);
            continue;
        }
        const uint32_t w = p->ring[p->rd], ts = p->ring[(p->rd + 1) & (RING_WORDS - 1)], pins = p->ring[(p->rd + 2) & (RING_WORDS - 1)];
        p->rd = (p->rd + 3) & (RING_WORDS - 1);
        p->acks++;
        if (p->two) p->k->ack_ts3(dec2(w >> 16), dec2(w & 0xFFFF), ts, 0);
        else p->k->ack_ts3((w & 0xFFFF) >> 8, w & 0xFF, ts, pins & 0xFFFF);   /* probes: GP11-GP15 only (GP16 and up are port 3's) */
        p->last_rx = to_ms_since_boot(get_absolute_time());
    }
}

/* ---- USB: one serial port a DB-25 ---- */
static int port_getc(const port_t *p) { uint8_t c; return (tud_cdc_n_available(p->itf) && tud_cdc_n_read(p->itf, &c, 1) == 1) ? (int)c : -1; }
static void port_put(const port_t *p, const char *s) {   /* a status line: bounded (a host that stopped reading must not hang the loop for both ports) */
    if (!tud_cdc_n_connected(p->itf)) return;
    uint32_t n = (uint32_t)strlen(s);
    for (uint32_t tries = 0; n && tries < 20000; tries++) { const uint32_t k = tud_cdc_n_write(p->itf, s, n); s += k; n -= k; if (!k) { tud_task(); tud_cdc_n_write_flush(p->itf); } }
    tud_cdc_n_write_flush(p->itf);
}

#ifndef LISTEN_ONLY
/* the host's 'Q': <len16 LE> <bytes>, streamed into the queue as it has room */
static void pump(port_t *p) {
    while (p->q_state && p->k->txq_space()) {
        const int ch = port_getc(p);
        if (ch < 0) return;
        p->q_t0 = time_us_32();
        if (p->q_state == 1) { p->q_len_lo = (uint32_t)ch; p->q_state = 2; }
        else if (p->q_state == 2) { p->q_left = p->q_len_lo | ((uint32_t)ch << 8); p->q_state = p->q_left ? 3 : 0; }
        else { const uint8_t b = (uint8_t)ch; p->k->txq_push(&b, 1); if (--p->q_left == 0) p->q_state = 0; }
    }
}
#endif

#ifndef LISTEN_ONLY
/* answer one request: STB low (I heard), then the byte after byte of the queue. Gives up after 20 ms without progress (the console waits 60 ms or more). */
static void feed_run(port_t *p) {
    port_t *other = &P[p->itf ^ 1];
    CP(0x50 + p->itf);
    gpio_put(p->stb_pin, 0);
    busy_wait_us(60);                                   /* "I heard": the cart (db_req) wants STB low on two reads ~7 us apart; dbio on 8 reads of ~1 us: 60 us holds both */
    absolute_time_t t0 = get_absolute_time();
    while (p->k->feed_state()) {
        watchdog_update(); tud_task(); pump(p); drain(other);
        if (!p->k->feed_present()) {
            drain(p);
            if (absolute_time_diff_us(t0, get_absolute_time()) > 20000) { p->k->feed_abort(); break; }
            continue;
        }
        gpio_put_masked(p->data_mask, enc(p, p->k->data()));
        gpio_set_dir_out_masked(p->data_mask);
        const uint32_t wr0 = ring_wr(p);
        gpio_put(p->stb_pin, 1);
        int taken = 0;
        /* THE ACK: a tight poll of the pin, so STB is down within tens of nanoseconds of the console's write (2026-11-23, the first console run of the feed - dbio.exe on the 1001, console fuzzer 3: the first byte was read
         * three times because this loop first ran get_absolute_time() and the other port's drain between looks, ~1-2 us, as long as the console takes to look at STB again after its ACK write, and STB was still high).
         * The ring is the fallback for a pulse the poll missed, and the other port's ring is drained every 64 looks; ~30 ms at most. */
        for (uint32_t look = 1; look < 2000000; look++) {
            if (gpio_get(p->ack_pin)) { taken = 1; break; }
            if ((look & 63) == 0) { if (ring_wr(p) != wr0) { taken = 1; break; } drain(other); }
        }
        gpio_put(p->stb_pin, 0);
        gpio_set_dir_in_masked(p->data_mask);               /* let go of the lines at once: the console's own write is driving them for the ACK */
        if (!taken) { p->k->feed_abort(); break; }
        p->k->feed_done();
        for (uint32_t spin = 0; spin < 3000000 && gpio_get(p->ack_pin); spin++) {}   /* the pulse is over before the next byte is put up */
        drain(p);                                           /* their words come through the FIFO: the core drops them as the console's ACKs of PC bytes */
        t0 = get_absolute_time();
    }
}

#endif   /* !LISTEN_ONLY */

/* THE SAMPLE-POINT SCAN: the delay n (0-31) between the two samples. The state machine is stopped, Y and the OSR set by executed instructions (set y, n; mov osr, y), the program restarted at its first instruction;
 * the clock's overhead (the cycles from the edge to the last push, n + 8, in 2-cycle units) follows, which also restarts the marks' time base. 'D' <n> over the serial port; the status line shows dly=. */
static void set_delay(port_t *p, uint32_t n) {
    if (n > 31) n = 31;
    pio_sm_set_enabled(p->pio, p->sm, false);
    pio_sm_exec(p->pio, p->sm, pio_encode_set(pio_y, n));
    pio_sm_exec(p->pio, p->sm, pio_encode_mov(pio_osr, pio_y));
    pio_sm_exec(p->pio, p->sm, pio_encode_jmp(p->pio_off));
    p->dly = n;
    pio_sm_set_enabled(p->pio, p->sm, true);
}

static void setup_port(port_t *p, const pio_program_t *prog, uint base, uint nbits_unused) {
    (void)nbits_unused;
    p->pio = pio0;
    p->sm = pio_claim_unused_sm(p->pio, true);
    const uint off = pio_add_program(p->pio, prog);
    p->pio_off = off;
    pio_sm_config c = p->two ? dbcap_ts2v_program_get_default_config(off) : dbcap_tsv_program_get_default_config(off);
    sm_config_set_in_pins(&c, base);
    sm_config_set_jmp_pin(&c, p->ack_pin);
    sm_config_set_in_shift(&c, false, true, p->two ? 32 : 16);   /* shift left, autopush at 32 / 16 bits: sample 0 in the high half, sample 1 the low; the count and the pins are explicit pushes */
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
    pio_sm_init(p->pio, p->sm, off, &c);
    set_delay(p, 6);                                          /* n = 6: the old fixed 9 cycles between the two samples */
    p->dmach = dma_claim_unused_channel(true);
    dma_channel_config dc = dma_channel_get_default_config(p->dmach);
    channel_config_set_transfer_data_size(&dc, DMA_SIZE_32);
    channel_config_set_read_increment(&dc, false);
    channel_config_set_write_increment(&dc, true);
    channel_config_set_dreq(&dc, pio_get_dreq(p->pio, p->sm, false));
    channel_config_set_ring(&dc, true, RING_BITS);          /* the write address wraps inside the ring */
    dma_channel_configure(p->dmach, &dc, p->ring, &p->pio->rxf[p->sm], 0x0FFFFFFFu, true);
}

#ifdef LISTEN_ONLY
#define LISTEN_FLAG 1u
#else
#define LISTEN_FLAG 0u
#endif
static void pin_in(uint i) { gpio_init(i); gpio_set_dir(i, GPIO_IN); gpio_pull_down(i); }
/* THE SIGNAL PINS HAVE NO INTERNAL PULL (2026-11-23, the cart session). The Pico 2 W's RP2350 is the A2 stepping (RP2350A0A2 on its package) and RP2350-E9 is real on it: an input with its pull-down enabled can latch HIGH after something above ~1 V has driven it, and the pull-down then does not bring it back. On the new GameShark's wiring one data line at a time sat stuck high (read high on every byte, even when the console wrote 00), a DIFFERENT line from run to run (D1, then D2, D4, D2, D7, ... 13 pin tests), and a rebuild or a touch cleared it for a while. The cart drives these lines itself while it writes, and the PIO reads them only at the ACK, so they need no pull; main_ts.c / the first Pico on the 1001 kept theirs and read well, so this is for the lines of the new boards. 'n' puts the pull-downs back, 'N' takes them off again. */
static void pin_in_nopull(uint i) { gpio_init(i); gpio_set_dir(i, GPIO_IN); gpio_disable_pulls(i); }

static uint32_t g_loops, g_wd_count, g_wd_last, g_wd_pc, g_pulls = 0;                                     /* main-loop passes: a hung port shows whether the loop itself still runs */

/* ONE port's status line to ANY port's serial port: '?' on either serial port prints BOTH lines, so a port that stopped answering (console fuzzer 3 and the cart session, 2026-11-23: port 1 went silent while port 3 kept answering) can still be read through the other.
 * txa: bytes free in this port's USB TX buffer (0 for long = the host stopped taking it); con: DTR seen; rxav: bytes waiting unread from the host; txclr: times the TX buffer was found full for 1.5 s and cleared; lp: main-loop passes (low 16 bits). */
static void print_status(const port_t *dst, const port_t *p) {
    static char line[420];                                   /* static: the main stack is small (and print_status runs under service_port's own buffers) */
    uint32_t od = 0;
    for (uint i = 0; i < 29; i++) if (pads_bank0_hw->io[i] & PADS_BANK0_GPIO0_OD_BITS) od |= 1u << i;
    snprintf(line, sizeof line, "DBCAP bytes=%u frames=%u ok=%u bad=%u held=%u diff=%u stage=%u mode=%u sample=%u ts=1 txq=%u probe=%u listen=%u od=%08x oe=%08x padoe=%08x port=%u ovr=%u drop=%u q=%u txa=%u con=%u rxav=%u txclr=%u lp=%u wd=%u last=%x pc=%x dly=%u pul=%u acks=%u misal=%u at=%u fw=%s\n",
             (unsigned)p->k->stat(DB_STAT_BYTES), (unsigned)p->k->stat(DB_STAT_FRAMES), (unsigned)p->k->stat(DB_STAT_OK), (unsigned)p->k->stat(DB_STAT_BAD), (unsigned)p->k->stat(DB_STAT_HELD),
             (unsigned)p->k->stat(DB_STAT_DIFF), (unsigned)p->k->stat(DB_STAT_LASTSTAGE), (unsigned)p->mode, (unsigned)p->sample, (unsigned)p->k->txq_fill(), (unsigned)p->probes,
             LISTEN_FLAG, (unsigned)od, (unsigned)sio_hw->gpio_oe, (unsigned)pio0->dbg_padoe, (unsigned)(p->two ? 3 : 1), (unsigned)p->ovr, (unsigned)p->drop, (unsigned)p->q_state,
             (unsigned)tud_cdc_n_write_available(p->itf), (unsigned)tud_cdc_n_connected(p->itf), (unsigned)tud_cdc_n_available(p->itf), (unsigned)p->txclr, (unsigned)(g_loops & 0xFFFF), (unsigned)g_wd_count, (unsigned)g_wd_last, (unsigned)g_wd_pc, (unsigned)p->dly, (unsigned)g_pulls, (unsigned)p->acks, (unsigned)p->misal, (unsigned)p->misal_at, FW_ID);
    port_put(dst, line);
}

/* THE PIN LOGGER ('L'): a logic analyzer for the first ten pins (GP0-GP7 data, GP8 ACK, GP9 STB) when a cable or a cart is in doubt (2026-11-23: the new GameShark 2.4's cart-to-Pico link showed no ACK at all while the console wrote its bytes). For up to 8 s or 256 changes the main loop does nothing but poll the pins; then each change is printed as
 * "PIN <us since the start> <GP9..GP0 in hex>" - which line moved, and when. The console's test (dbio, a mark byte written to 1F060008h) is run while it is armed. USB is not serviced while it polls (the watchdog is fed), so nothing is sent until it finishes. */
#ifndef LISTEN_ONLY
#if PICO_RP2350
#define LOG_EVENTS 256u
#else
#define LOG_EVENTS 64u                  /* the RP2040 build is within a few KB of its RAM */
#endif
/* the port's ten pins in one layout whichever port: bits 0-7 data, bit 8 ACK, bit 9 STB (port 1: GP0-GP9; port 3: GP16-GP22 and GP26 for DATA0-7, GP27 ACK, GP28 STB) */
static inline uint32_t port_pins(const port_t *p) {
    const uint32_t g = gpio_get_all();
    if (!p->two) return g & 0x3FFu;
    return ((g >> 16) & 0x7Fu) | (((g >> 26) & 1u) << 7) | (((g >> 27) & 1u) << 8) | (((g >> 28) & 1u) << 9);
}
static void pin_logger(port_t *p) {
    static uint32_t ev_t[LOG_EVENTS], ev_v[LOG_EVENTS];
    uint32_t n = 0, last = port_pins(p);
    const uint32_t t0 = time_us_32();
    CP(0xA0);
    while (n < LOG_EVENTS && (uint32_t)(time_us_32() - t0) < 8000000u) {
        const uint32_t v = port_pins(p);
        if (v != last) { ev_t[n] = time_us_32() - t0; ev_v[n] = v; n++; last = v; }
        watchdog_update();
    }
    char line[48];
    snprintf(line, sizeof line, "\nPINLOG %u changes in %u us, start %03x\n", (unsigned)n, (unsigned)(time_us_32() - t0), (unsigned)port_pins(p));
    port_put(p, line);
    for (uint32_t i = 0; i < n; i++) { watchdog_update(); snprintf(line, sizeof line, "PIN %u %03x\n", (unsigned)ev_t[i], (unsigned)ev_v[i]); port_put(p, line); }
    port_put(p, "PINLOG end\n");
}
#endif

static void service_port(port_t *p) {
    CP(0x30 + p->itf);
    drain(p);
#ifndef LISTEN_ONLY
    if (p->k->feed_state()) { feed_run(p); p->last_stb = 2; }   /* feed_run leaves the STB pin low: forget what the loop last drove, or STB stays low for good (db_present then saw no STB: the first console run, 2026-11-23) */
#endif
    const uint32_t stb = p->k->stb();
    if (stb != p->last_stb) { gpio_put(p->stb_pin, stb); p->last_stb = stb; }
    if (p->mode == 1 && !stb) { busy_wait_us(5); p->k->rearm(); }
    CP(0x60 + p->itf);
    static uint8_t buf[256];
    /* a TX buffer found full for 1.5 s with a program on the port: the host (or the USB stack) has stopped taking it; clear it so the stream and the answers can flow again (counted: txclr) */
    if (tud_cdc_n_connected(p->itf) && tud_cdc_n_write_available(p->itf) == 0) {
        const uint32_t t = time_us_32() | 1u;
        if (!p->tx_full_t0) p->tx_full_t0 = t;
        else if ((uint32_t)(t - p->tx_full_t0) > 1500000u) { tud_cdc_n_write_clear(p->itf); p->txclr++; p->tx_full_t0 = 0; }
    } else p->tx_full_t0 = 0;
    CP(0x82);
    uint32_t room = tud_cdc_n_connected(p->itf) ? tud_cdc_n_write_available(p->itf) : sizeof buf;
    if (room > sizeof buf) room = sizeof buf;
    CP(0x83);
    const uint32_t n = room ? p->k->pop(buf, room) : 0;
    CP(0x84);
    if (n) { if (tud_cdc_n_connected(p->itf)) { tud_cdc_n_write(p->itf, buf, n); CP(0x85); tud_cdc_n_write_flush(p->itf); CP(0x86); } else p->drop += n; }
#ifndef LISTEN_ONLY
    CP(0x87);
    pump(p);
    CP(0x88);
    /* A Q whose host went quiet (dbsend died mid-upload, a bridge dropped): the rest of the Q would swallow every later command as payload and the port would look dead. 200 ms without a byte, with room in the queue, drops it. */
    if (p->q_state && p->k->txq_space() && (uint32_t)(time_us_32() - p->q_t0) > 200000u) p->q_state = 0;
    const int chr = p->q_state ? -1 : port_getc(p);
#else
    const int chr = port_getc(p);
#endif
    if (chr >= 0) CP(0x90);   /* a command byte: any hang from here is in its handler */
    if (p->d_state && chr >= 0) { p->d_state = 0; set_delay(p, (uint32_t)chr); p->k->set_clock((uint32_t)(2000000000000ull / (uint64_t)clock_get_hz(clk_sys)), (p->dly + 8 + 1) / 2); p->k->init(p->mode, p->sample); p->last_stb = 2; port_put(p, "\nSD ok\n"); }
    else if (chr == 'D') p->d_state = 1;
    else if (chr == '0' || chr == '1') { p->mode = (uint32_t)(chr - '0'); p->k->init(p->mode, p->sample); p->last_stb = 2; }
    else if (chr == 's' || chr == 'S') { p->sample = chr == 'S'; p->k->init(p->mode, p->sample); p->last_stb = 2; }
    else if (chr == 'P') { p->probes ^= 1; p->k->set_probe(p->probes); }
#ifndef LISTEN_ONLY
    else if (chr == 'C') { p->k->txq_clear(); }
    else if (chr == 'L') { pin_logger(p); }
    /* THE PULL-DOWN SWITCH ('N' off, 'n' on; port 1's GP0-GP8, the data lines and ACK). 2026-11-23: on the new Pico 2 W the data lines and ACK stayed high after the cart drove them (D2 and ACK read high between writes, D1 and ACK stuck high after an FF byte): the signature of RP2350-E9, a pad with its pull-down enabled latching high after being driven above ~1 V. N takes the internal pull-downs off those pads so the A/B test needs no reflash; n puts them back. The status line shows pul=. */
    else if ((chr == 'N' || chr == 'n') && !p->two) { for (uint i = 0; i <= 8; i++) { if (chr == 'N') gpio_disable_pulls(i); else gpio_pull_down(i); } g_pulls = (chr == 'n'); }
    else if (chr == 'H') { CP(0xEE); for (;;) {} }   /* THE WATCHDOG TEST: hang on purpose; the 3 s watchdog must reboot the Pico and the status line then reads wd=1 last=ee */
    else if (chr == 'Q') { p->q_state = 1; p->q_t0 = time_us_32(); }
    else if (chr == 'R') {
        if (p->reset_pin < 0) port_put(p, "\nNO RESET LINE ON THIS PORT\n");
        else {                                                    /* the console's /RESET: low for 100 ms, then let go - never driven high */
            gpio_put((uint)p->reset_pin, 0); gpio_set_dir((uint)p->reset_pin, GPIO_OUT);
            busy_wait_ms(100);
            gpio_set_dir((uint)p->reset_pin, GPIO_IN); gpio_disable_pulls((uint)p->reset_pin);
            port_put(p, "\nRESET 100ms\n");
        }
    }
#endif
    CP(0x70 + p->itf);
    const uint32_t now = to_ms_since_boot(get_absolute_time());
    /* the idle status line (every second once the console is quiet) goes out ONLY while the serial port has room for it and a program has the port open: with nobody reading, 220 bytes a second filled the 4 KB TX buffer in ~20 s and the old unbounded print then spun for ever (console fuzzer 3, 2026-11-23: 2,711 bytes of stream unread, port 1 stopped answering). A '?' always answers (bounded). */
    if (chr == '?') { p->last_status = now; print_status(p, p); print_status(p, &P[p->itf ^ 1]); }   /* both ports' lines on whichever port asked, THE ASKED PORT'S OWN FIRST (the tools take the first line after a ? as their own: dbsend's txq, --wait-drain) */
    else if (now - p->last_status > 1000 && now - p->last_rx > 2000 && p->k->stat(DB_STAT_FILL) == 0 && tud_cdc_n_connected(p->itf) && tud_cdc_n_write_available(p->itf) > 1024) { p->last_status = now; print_status(p, p); }
}

/* A HARDFAULT (a wild pointer, a stack overflow): record the faulting PC in scratch[3], mark scratch[0] = FA17 and spin; the watchdog then reboots the Pico and the status line shows last=fa17 pc=<address> (arm-none-eabi-addr2line on the same build's ELF names the line). */
void hf_c(uint32_t *sp) { watchdog_hw->scratch[3] = sp[6]; watchdog_hw->scratch[0] = 0xFA17; for (;;) {} }
static void __attribute__((naked)) hardfault_entry(void) { __asm volatile("mrs r0, msp\n\tldr r1, =hf_c\n\tbx r1\n");   /* a long jump: `b` is only +-2 KB on the RP2040's Cortex-M0+ and hf_c can sit farther than that */ }

int main(void) {
    exception_set_exclusive_handler(HARDFAULT_EXCEPTION, hardfault_entry);
    static uint32_t wd_count_seen, wd_last_seen;
    if (watchdog_caused_reboot()) { watchdog_hw->scratch[1]++; watchdog_hw->scratch[2] = watchdog_hw->scratch[0]; }
    else { watchdog_hw->scratch[1] = 0; watchdog_hw->scratch[2] = 0; watchdog_hw->scratch[3] = 0; }
    wd_count_seen = watchdog_hw->scratch[1]; wd_last_seen = watchdog_hw->scratch[2];
    g_wd_count = wd_count_seen; g_wd_last = wd_last_seen; g_wd_pc = watchdog_hw->scratch[3];   /* scratch[3]: the faulting PC if last == fa17 (stale otherwise) */
    CP(0x10);
    tusb_init();
    for (int i = 0; i < 2; i++) { gpio_init(P[i].stb_pin); gpio_set_dir(P[i].stb_pin, GPIO_OUT); gpio_put(P[i].stb_pin, 0); }
    for (uint i = 0; i <= 8; i++) pin_in_nopull(i);                              /* port 1: data GP0-GP7, ACK GP8 (SIO function: the PIO reads the pad whatever the function, and the feed drives through SIO) */
    for (uint i = 11; i <= 15; i++) pin_in(i);                            /* port 1's probes */
    gpio_init(10); gpio_set_dir(10, GPIO_IN); gpio_disable_pulls(10);     /* RESET: released, never high */
    for (uint i = 16; i <= 22; i++) pin_in_nopull(i);                            /* port 3: data GP16-GP22, GP26 (DATA7), ACK GP27 */
    pin_in_nopull(26); pin_in_nopull(27);
    setup_port(&P[0], &dbcap_ts_program, 0, 9);
    setup_port(&P[1], &dbcap_ts2_program, 16, 16);
    const uint32_t unit_ps = (uint32_t)(2000000000000ull / (uint64_t)clock_get_hz(clk_sys));   /* one count = two state-machine cycles; the PIO clock is the system clock */
    for (int i = 0; i < 2; i++) { P[i].k->init(P[i].mode, P[i].sample); P[i].k->set_clock(unit_ps, OVERHEAD_UNITS); P[i].last_stb = 2; }
#ifdef LISTEN_ONLY
    /* THE LISTEN-ONLY BUILD (pico_dbcap2_ro_<board>.uf2): no feed, no Q / C / R, the core never starts a feed, and the pad output-disable bit set after the last gpio_set_function on every pad but the two STBs (GP9, GP28):
     * whatever the SIO or the PIO says, the data, ACK, RESET and probe pads stay high-Z. For the first run on a new wiring, before the full firmware drives anything; the status line reads it back (od= has every bit of GP0-GP28 but 9 and 28). */
    for (int i = 0; i < 2; i++) P[i].k->listen_only(1);
    for (uint i = 0; i <= 28; i++) if (i != P[0].stb_pin && i != P[1].stb_pin) hw_set_bits(&pads_bank0_hw->io[i], PADS_BANK0_GPIO0_OD_BITS);
#endif
    pio_sm_set_enabled(P[0].pio, P[0].sm, true);
    pio_sm_set_enabled(P[1].pio, P[1].sm, true);
    watchdog_enable(3000, 1);                        /* pause_on_debug: a debugger halts the count */
    for (;;) {
        g_loops++;
        watchdog_update();
        CP(0x20);
        tud_task();
        service_port(&P[0]);
        service_port(&P[1]);
    }
}
