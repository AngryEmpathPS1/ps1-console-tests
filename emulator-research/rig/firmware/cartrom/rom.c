/*
 * cartrom/rom.c - our cart boot ROM (v1 2026-11-16, v2 2026-11-17): the POWER-ON SNAPSHOT at
 * Pre-Boot, the SHELL-ENTRY BREAK armed for later, a second snapshot at that break, and then the TEST RUNNER copied from the cart
 * into RAM and started. crt.s holds the header, the two
 * ways in and the probes that have to be assembly.
 *
 * ONE SOURCE, TWO CARTS (tools/cartbuild.js builds it twice): CART_KIND 1 is the GameShark 1.99 in the SCPH-1001 (SST29EE020,
 * 256 KB: cart.bin), 2 the Power Replay III in the SCPH-5501-u2 (AM29F010, 128 KB: cart128.bin). Both send the core frames; the
 * GameShark build adds the slow extras (power-on VRAM, the CD's cold start, SPU RAM)
 * in a frame of their own after the core one.
 *
 * RUNS FROM THE CART, UNCACHED (KSEG1), so: no initialised or zeroed globals (nothing would set them up) - locals and constants
 * only - and every wait bounded (a console with interrupts off is deaf until someone presses
 * RESET). An instruction fetched from the cart's 8-bit bus costs ~26 cycles (a development board read 26 a
 * word), so spin limits are counted in loop passes of ~150 cycles, and timed waits use Timer 2 (clk below).
 *
 * THE ESCAPES: the cart's own switch OFF (Datel: 1F020018h bit 0, psx-spx "Cheat Devices - Datel I/O"; the Power Replay III's
 * is the same bit, read both ways on the 5501) makes both entries return at once,
 * before anything is touched - the console boots as if no cart were there. A pad button held when the break comes (about two
 * seconds after power-on) boots on as normal too. Nothing here stores into 1F000000h-1F07FFFFh: only the flasher writes the chip.
 */
#include <stdint.h>

#ifndef CART_KIND
#error "CART_KIND: 1 the GameShark build, 2 the Power Replay III build (tools/cartbuild.js)"
#endif
#define EXTRAS (CART_KIND == 1)

#define R8(a)  (*(volatile uint8_t  *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define R32(a) (*(volatile uint32_t *)(a))
#define MFC0(r) ({ uint32_t v_; __asm__ volatile("mfc0 %0, $" #r "\n\tnop" : "=r"(v_)); v_; })
#define MTC0(r, v) __asm__ volatile("mtc0 %0, $" #r "\n\tnop" :: "r"((uint32_t)(v)))

#define CART_SWITCH 0x1F020018u     /* bit 0: 0 = off */
#define SIO1_DATA   0x1F801050u
#define SIO1_STAT   0x1F801054u
#define SIO1_MODE   0x1F801058u
#define SIO1_CTRL   0x1F80105Au
#define SIO1_BAUD   0x1F80105Eu
#define JOY_DATA    0x1F801040u
#define JOY_STAT    0x1F801044u
#define JOY_MODE    0x1F801048u
#define JOY_CTRL    0x1F80104Au
#define JOY_BAUD    0x1F80104Eu
#define T2_COUNT    0x1F801120u
#define GP0         0x1F801810u
#define GP1         0x1F801814u
#define GPUREAD     0x1F801810u
#define GPUSTAT     0x1F801814u
#define CD_IDX      0x1F801800u
#define IDENT_ROM   0xBF00FF00u     /* tools/cartbuild.js: "AEIDENT2", kind, the runner's sha1, the sources' hash (64 bytes); (v4) the
                                     * payload directory follows at +40h: 'AEPAYLD1', then {id, cpu address, size, sha1[0:4]} x up to 11 */
#define SHELL_ENTRY 0x80030000u     /* where the BIOS goes once its kernel is up (no disc: the shell; a disc: the shell too) */
#define COLD_PAD    0x1F800300u     /* the cold block between Pre-Boot and the break: the scratchpad's last 256 bytes */
#define COLD_RAM    0xA0190000u     /* ... and from the break on: 64 KB past the runner's 80180000h (16 KB image), below every
                                     * test's stack, outside its log (80140000h-8017FFFFh) and kernel snapshot (80130000h) */
#define MARK_HI     0xAE5Au         /* RAM 4Ch's upper half when this ROM wrote it the boot before (power_marker) */
#define ROM_VERSION 5
#define HOOK_TAG    0xAE000000u     /* BDAM's top byte while a mid-game hook is armed (v3: hook_main) */

extern void brk_entry(void);
extern void flush_icache(void);
extern uint32_t icache_rd(uint32_t addr, uint32_t cachectl);
extern void gte_read(uint32_t *out);
extern uint32_t t2_bracket(uint32_t kind);
extern void refresh_probe(uint16_t *sum, uint8_t *cnt, uint32_t n, volatile uint32_t *ramword);
extern void words_hash(const volatile uint32_t *src, uint32_t words, uint32_t *out);
extern void gpuread_hash(uint32_t words, uint32_t *out);

/* The owner and version, kept in the image where a dump shows them. */
__attribute__((used)) static const char OWNER[] = "AngryEmpath cart boot ROM v3 (2026-11-17) - cartrom/, owner AngryEmpath";

static int switch_off(void) { return (R8(CART_SWITCH) & 1) == 0; }

/* ---- a clock: Timer 2 extended to 32 bits (read at least every 65,535 of its counts; its source is as the BIOS left it, which
 * the frame records - T2.MODE - so every time below is in Timer 2's counts) ---- */
typedef struct { uint32_t last, t; } clk_t;
static void clk_start(clk_t *c) { c->last = R16(T2_COUNT); c->t = 0; }
static uint32_t clk(clk_t *c) { const uint32_t n = R16(T2_COUNT); c->t += (n - c->last) & 0xFFFF; c->last = n; return c->t; }

/* ---- the way out: SIO1 at 115,200 8N1 (BAUD 18 with MUL16, the runner's and Unirom's rate), or a block of memory ---- */
/* (v4, GameShark only) THE DB-25 COMMS LINK as a second way out : the Datel cart's PC port, psx-spx "Datel DB25 Comms Link
 * Protocol" as the firmware speaks it and our emulator models it: the PC raises STB (1F020010h bit 0) with a byte on the lines;
 * the console reads it (1F060000h) and writes its own to 1F060008h, which pulses ACK and drops STB. So the console's bytes are the stream
 * and the PC's only say "go". One byte is one exchange; the PC (pico-dbcap/) answers within microseconds, or the path is dropped after a
 * 2,000-pass wait (~15 ms) and the SIO1 way out goes on alone. The ONE store this ROM makes into 1F000000h-1F07FFFFh is this byte store
 * to 1F060008h: the comms out register, not the flash (the chip's windows are 1F000000h-1F01FFFFh and 1F040000h-1F05FFFFh), the write
 * Datel's own firmware makes for every byte. Never on the Power Replay (no comms port). */
#define COMMS_STB 0x1F020010u
#define COMMS_IN  0x1F060000u
#define COMMS_OUT 0x1F060008u
#if EXTRAS
/* STB high within ~2 ms of reads: a Pico that drops STB after each ACK (pico-dbcap mode 1) is low for a few microseconds, so a single read can miss it */
static int comms_present(void) { for (uint32_t n = 0; n < 200; n++) if (R8(COMMS_STB) & 1) return 1; return 0; }
#endif
typedef struct { uint32_t sum; int ok; volatile uint8_t *mem; uint32_t n, cap; clk_t *c; int db, nosio; uint32_t nack, stbmax, stbpost; } link_t;   /* db: also out the DB-25; nosio: not SIO1; nack, stbmax, stbpost: the DBLINK record's counters */
#if EXTRAS
/* 1 sent; 0 no PC is answering. The counters are the DBLINK record (stage 11h, tag 5Bh): how many bytes went, the longest wait for STB (reads), and the first ACK's aftermath - 32 reads of
 * 1F020010h right after the first byte's write, bit 0 each, so what STB shows the cart right after an ACK is on record (the first console run, 2026-11-17, read FC in the Pre-Boot frame's
 * CARTIO with the Pico's STB high: that record is read mid-frame, between ACKs) */
static int comms_put(link_t *l, uint32_t b) {
    uint32_t n = 0;
    for (; !(R8(COMMS_STB) & 1); n++) if (n > 2000) return 0;
    if (n > l->stbmax) l->stbmax = n;
    (void)R8(COMMS_IN);                                 /* the PC's byte: taken first, as the firmware does */
    R8(COMMS_OUT) = (uint8_t)b;
    if (l->nack++ == 0) { uint32_t m = 0; for (uint32_t i = 0; i < 32; i++) m |= (R8(COMMS_STB) & 1u) << i; l->stbpost = m; }
    return 1;
}
/* ---- THE PC'S BYTES (v5; wanted here: PC -> console over the DB-25 - the boot mode, an uploaded program, a running test's inputs) ----
 * The console ASKS and the PC answers - nothing arrives that was not asked for, so no byte of a frame in flight is ever taken for the PC's. REQUEST: three bytes written the
 * usual way - AFh, n (low), n (high) - then the Pico (pico-dbcap/main_ts.c, the new firmware) DROPS STB for >= 20 us ("I heard"), and presents the n bytes one at a time:
 * data on the lines, STB high; the console reads 1F060000h and writes 1F060008h (the ACK: its value is not used); the Pico lets go of the lines, drops STB, presents the next. The old
 * firmware never drops STB (the wait below runs out after ~3,000 reads and the caller goes on without), and a Pico with nothing queued stalls with STB low until its own timeout (20 ms: the caller
 * waits longer), so a boot with the Pico and no command costs ~50 ms at Pre-Boot. A byte is taken on STB's high; the two reads after the ACK give the Pico time to drop it before the next look.
 * The Pico drives GP0-GP7 ONLY for a byte it was asked for (README "The DB-25 pipe"): until then they stay inputs. */
static int db_req(uint32_t n) {
    link_t l = { 0, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0 };
    if (!comms_put(&l, 0xAF) || !comms_put(&l, n & 0xFF) || !comms_put(&l, (n >> 8) & 0xFF)) return 0;
    /* "heard" is STB LOW ON TWO READS IN A ROW, not one (2026-11-23, console fuzzer 3, dbio.exe on the 1001 + pico_dbcap2: the STB bit dips for a moment right after the ACK write; one read of it took the dip for the Pico's
     * "I heard", the next wait-for-high found STB high again (the Pico needs a few us to see the request) and read the data lines before byte 0 was on them: byte 0 twice, the one-byte lag, the last byte never taken,
     * and the console's next write eaten as its ACK. dbio with 8 reads in a row read 00 11 22 .. ff and the frame and marks arrived. A read here is ~7 us (uncached ROM), far longer than the dip, so two is enough and fits
     * the Pico's 60 us low window with room; the old firmware never drops STB and the bound runs out as before.) */
    uint32_t low = 0;
    for (uint32_t k = 0; low < 2; k++) { if (k > 3000) return 0; if (R8(COMMS_STB) & 1) low = 0; else low++; }
    return 1;
}
static int db_get(uint8_t *dst, uint32_t n, uint32_t first, uint32_t spin) {   /* 1: all n arrived; first / spin: reads of STB to wait for the first byte / each later one */
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t lim = i ? spin : first;
        uint32_t k = 0;
        while (!(R8(COMMS_STB) & 1)) if (++k > lim) return 0;
        dst[i] = R8(COMMS_IN);
        R8(COMMS_OUT) = 0;
        (void)R8(COMMS_STB); (void)R8(COMMS_STB);
    }
    return 1;
}
/* the boot command: [B1][mode | test << 4][B1 ^ arg ^ 5A] (B1: a mode; B2: a program follows at the break); 0 = none */
static uint32_t db_boot_cmd(uint32_t *arg) {
    uint8_t b[3];
    if (!db_req(3) || !db_get(b, 3, 60000, 60000)) return 0;
    if ((b[0] != 0xB1 && b[0] != 0xB2) || b[2] != (uint8_t)(b[0] ^ b[1] ^ 0x5A)) return 0;
    *arg = b[1];
    return b[0];
}
#endif
static void tx(link_t *l, uint32_t b) {
    if (!l->ok) return;
    if (l->mem) { if (l->n < l->cap) { l->mem[l->n++] = (uint8_t)b; l->sum += b & 0xFF; } else l->ok = 0; return; }
    if (l->c) clk(l->c);                                /* a byte is ~2,940 cycles: the clock never misses a wrap while sending */
#if EXTRAS
    if (l->db && !comms_put(l, b)) l->db = 0;              /* the PC on the DB-25 stopped answering: that way out is off */
#endif
    if (l->nosio) { l->sum += b & 0xFF; if (!l->db) l->ok = 0; return; }
    for (uint32_t n = 0; !(R16(SIO1_STAT) & 1); n++) if (n > 20000) { if (l->db) { l->nosio = 1; l->sum += b & 0xFF; } else l->ok = 0; return; }   /* TX ready needs CTS: ~0.1 s */
    R8(SIO1_DATA) = (uint8_t)b; l->sum += b & 0xFF;
}
static void tx32(link_t *l, uint32_t v) { tx(l, v); tx(l, v >> 8); tx(l, v >> 16); tx(l, v >> 24); }
static void txs(link_t *l, const char *s) { while (*s) tx(l, (uint8_t)*s++); }
static void rec_head(link_t *l, uint32_t tag, uint32_t width, uint32_t count, uint32_t addr) { tx(l, tag); tx(l, width); tx(l, count); tx(l, count >> 8); tx32(l, addr); }
static void rec_words(link_t *l, uint32_t tag, uint32_t addr, const uint32_t *v, uint32_t n) { rec_head(l, tag, 4, n, addr); for (uint32_t i = 0; i < n; i++) tx32(l, v[i]); }
static void rec_bytes(link_t *l, uint32_t tag, uint32_t addr, const volatile uint8_t *v, uint32_t n) { rec_head(l, tag, 1, n, addr); for (uint32_t i = 0; i < n; i++) tx(l, v[i]); }
static void frame_open_m(link_t *l, uint32_t stage, uint32_t mw) {   /* mw: the boot's mode word (modes.inc), 0 for the plain frames */
    txs(l, "AESNAP01");
    l->sum = 0;
    const uint32_t st[4] = { stage, ROM_VERSION, CART_KIND, mw };
    rec_words(l, 0x0F, 0, st, 4);                       /* STAGE: 1 Pre-Boot, 2 the shell break, 3 the cold block, 11h extras; word 3 the mode (v4) */
}
static void frame_open(link_t *l, uint32_t stage) { frame_open_m(l, stage, 0); }
static void frame_close(link_t *l) {
    tx(l, 0xFF);
    const uint32_t sum = l->sum;
    tx32(l, sum);
    txs(l, "\nENDSNAP\n");
}
static void tx_drain(link_t *l) { for (uint32_t n = 0; l->ok && !l->mem && !l->nosio && !(R16(SIO1_STAT) & 4); n++) if (n > 20000) break; }

/* A register list read as it goes out: tag, width, count, address (tools/cartsnap.js names them). Not read: the SPU's transfer
 * FIFO (1F801DA8h, a read takes a word from it) and the CD's other registers (cd_capture: their meaning depends on the index). */
typedef struct { uint8_t tag, width; uint16_t count; uint32_t addr; } rec_t;
static void rec_list(link_t *l, const rec_t *e, uint32_t n, const uint32_t *joy, const uint32_t *ist) {
    /* (v4) joy / ist: SIO0's four registers and I_STAT / I_MASK as found, taken before this ROM read the pad; the frame keeps
     * v2's records and says what they were at power-on, not what the pad read left. NULL: read them live. */
    for (uint32_t r = 0; r < n; r++, e++) {
        rec_head(l, e->tag, e->width, e->count, e->addr);
        for (uint32_t i = 0; i < e->count; i++) {
            const uint32_t a = e->addr + i * e->width;
            uint32_t v = e->width == 4 ? R32(a) : e->width == 2 ? R16(a) : R8(a);
            if (joy && e->tag == 0x11) v = joy[(a - JOY_STAT) == 0 ? 0 : (a - JOY_MODE) == 0 ? 1 : (a - JOY_CTRL) == 0 ? 2 : 3];
            if (ist && e->tag == 0x12) v = ist[i];
            for (uint32_t k = 0; k < e->width; k++) tx(l, v >> (8 * k));
        }
    }
}
static const rec_t RECS[] = {   /* v1's snapshot, unchanged (a v1 frame and a v2 one compare field by field) */
    { 0x01, 4, 9, 0x1F801000u },   /* memory control: EXP1/EXP2 bases, the Delay/Size registers, COM_DELAY */
    { 0x01, 4, 1, 0x1F801060u },   /* RAM_SIZE */
    { 0x02, 4, 1, 0xFFFE0130u },   /* cache control */
    { 0x11, 4, 1, JOY_STAT }, { 0x11, 2, 1, JOY_MODE }, { 0x11, 2, 1, JOY_CTRL }, { 0x11, 2, 1, JOY_BAUD },   /* SIO0 */
    { 0x12, 4, 2, 0x1F801070u },   /* I_STAT, I_MASK */
    { 0x13, 4, 32, 0x1F801080u },  /* DMA: seven channels' MADR BCR CHCR, DPCR, DICR, 10F8h, 10FCh */
    { 0x14, 4, 12, 0x1F801100u },  /* timers 0-2: count, mode, target (a mode read clears its reached bits) */
    { 0x15, 1, 1, 0x1F801800u },   /* CD index/status */
    { 0x16, 4, 1, 0x1F801814u },   /* GPUSTAT */
    { 0x17, 4, 1, 0x1F801824u },   /* MDEC status */
    { 0x18, 2, 212, 0x1F801C00u }, /* SPU 1C00h-1DA7h */
    { 0x18, 2, 299, 0x1F801DAAu }, /* SPU 1DAAh-1FFFh */
    { 0x20, 4, 64, 0x80000000u },  /* RAM: 256 bytes from each of five places (power-on contents but what the BIOS wrote) */
    { 0x20, 4, 64, 0x80000100u },
    { 0x20, 4, 64, 0x80010000u },
    { 0x20, 4, 64, 0x80100000u },
    { 0x20, 4, 64, 0x801F0000u },
    { 0x21, 4, 256, 0x1F800000u }, /* the scratchpad, all 1 KB */
};
static const rec_t RECS_IO[] = {   /* v2: what nothing had read - the cart's own I/O (both switch bytes, the comms byte), EXP2 */
    { 0x0D, 1, 32, 0x1F020000u },  /* the cart's I/O: Datel's 1F020010h STB, 1F020018h switch (bit 0); the Power Replay decodes bit 2 */
    { 0x0D, 1, 1, 0x1F060000u },   /* Datel's comms byte (the GameShark reads 00h, the Power Replay FFh, 2026-11-17) */
    { 0x0E, 1, 80, 0x1F802000u },  /* EXP2 1F802000h-1F80204Fh (the dev board's DUART and POST): nothing has driven it since reset */
};
static const rec_t RECS_BRK[] = {   /* at the shell break: what the kernel's boot made of them */
    { 0x01, 4, 9, 0x1F801000u }, { 0x01, 4, 1, 0x1F801060u }, { 0x02, 4, 1, 0xFFFE0130u },
    { 0x12, 4, 2, 0x1F801070u }, { 0x13, 4, 32, 0x1F801080u }, { 0x14, 4, 12, 0x1F801100u },
    { 0x15, 1, 1, 0x1F801800u }, { 0x16, 4, 1, 0x1F801814u }, { 0x17, 4, 1, 0x1F801824u },
    { 0x18, 2, 32, 0x1F801D80u },  /* the SPU's control block 1D80h-1DBFh */
    { 0x21, 4, 256, 0x1F800000u }, /* the scratchpad again: did the boot touch it (the cold block's last 256 bytes are ours) */
};

/* ---- the probes: each an answer to a session's ask ---- */

/* The power-on / RESET marker (tooling's ask): RAM 4Ch survives the BIOS's clear (v1's vectorprobe), so this ROM leaves
 * AE5Ah:count there; a boot that finds it came from a RESET (DRAM kept its contents) - or the RAM held that by chance (1 in 65,536).
 * hwtests/softreset (the runner's soft reset: a jump to BFC00000h, which resets no GPU, SPU, CD or COP0) leaves AE5Bh:count;
 * (v4) the warm-reset test (modes2.inc) leaves AE5Ch:count, WARM 3 here: a RESET that finds the planted patterns.
 * Out: the four words at 40h-4Fh as found, then WARM (0 power-on, 1 RESET, 2 the soft reset, 3 the warm test) and the count. */
static void power_marker(uint32_t *pw) {
    for (int i = 0; i < 4; i++) pw[i] = R32(0xA0000040u + 4 * i);
    const uint32_t hi = pw[3] >> 16;
    pw[4] = hi == MARK_HI ? 1 : hi == MARK_HI + 1 ? 2 : hi == MARK_HI + 2 ? 3 : 0;
    pw[5] = pw[4] ? (pw[3] & 0xFFFF) + 1 : 1;
}

/* The CD before anything acknowledges it (fable-cd's ask): the index / status, the interrupt flag and enable, and the response
 * FIFO drained (status bit 5): does the drive already hold an answer at Pre-Boot? Nothing is written but the index, which is put
 * back. Out: status, IF, IE, the status after, the count, then up to 16 bytes (packed four to a word). */
static void cd_capture(uint32_t *cd) {
    const uint32_t st = R8(CD_IDX);
    R8(CD_IDX) = 1; const uint32_t ifl = R8(0x1F801803u);
    R8(CD_IDX) = 0; const uint32_t ie = R8(0x1F801803u);
    uint32_t n = 0;
    for (int i = 0; i < 4; i++) cd[5 + i] = 0;
    while ((R8(CD_IDX) & 0x20) && n < 16) { cd[5 + (n >> 2)] |= (uint32_t)R8(0x1F801801u) << (8 * (n & 3)); n++; }
    cd[0] = st; cd[1] = ifl; cd[2] = ie; cd[3] = R8(CD_IDX); cd[4] = n;
    R8(CD_IDX) = st & 3;
}

/* The GPU's registers before the BIOS has reset it (GPU timing 2's ask): GPUREAD as it powers up, then GP1(10h) GetInfo 2, 3, 4,
 * 5 (texture window, draw area top-left / bottom-right, offset) and 7 (the version; the old 160-pin GPU answers none, GPUREAD
 * keeps its last value: psx-spx GP1(10h)). Out: GPUREAD, GPUSTAT, then the five answers. */
static void gpu_info(uint32_t *g) {
    g[0] = R32(GPUREAD); g[1] = R32(GPUSTAT);
    static const uint8_t Q[5] = { 2, 3, 4, 5, 7 };
    for (int i = 0; i < 5; i++) { R32(GP1) = 0x10000000u | Q[i]; for (volatile int d = 0; d < 4; d++) {} g[2 + i] = R32(GPUREAD); }
}

/* The SPU: running before anyone touches it (the SPU session's idea 5)? SPUSTAT, ENDX and SPUCNT, then the same ~2 ms of Timer 2
 * later (if the capture half (SPUSTAT bit 11) or ENDX moved with SPUCNT still at power-on, the sample clock runs from reset).
 * Out: SPUCNT, SPUSTAT, ENDX lo, hi; the same again; the counts between. */
static void spu_twice(uint32_t *s, clk_t *c) {
    s[0] = R16(0x1F801DAAu); s[1] = R16(0x1F801DAEu); s[2] = R16(0x1F801D9Cu); s[3] = R16(0x1F801D9Eu);
    const uint32_t t0 = clk(c);
    while (clk(c) - t0 < 67738) {}                      /* 2 ms at the system clock (33,868,800 Hz); in T2's own counts */
    s[8] = clk(c) - t0;
    s[4] = R16(0x1F801DAAu); s[5] = R16(0x1F801DAEu); s[6] = R16(0x1F801D9Cu); s[7] = R16(0x1F801D9Eu);
}

/* The video's phase against the CPU from Pre-Boot on (the audit's finding 1: GPUSTAT bit 31 is set at the runner's landing in
 * 10 of 11 v8 logs, never on this core; GPU timing 2's video phase at a fixed cycle): GPUSTAT polled for 1.2 frames, every change
 * of bits 31, 28-26, 13 kept with its Timer 2 time. Out: pairs (time, GPUSTAT), the first at time 0; the poll count beside them
 * gives the instrument's resolution (time / polls). */
#define VID_MAX 320
static uint32_t video_trace(uint32_t *ev, clk_t *c, uint32_t *polls) {
    const uint32_t MASK = 0x9C002000u;
    uint32_t n = 0, p = 0, last = R32(GPUSTAT);
    const uint32_t t0 = clk(c);
    ev[0] = 0; ev[1] = last; n = 1;
    for (;;) {
        const uint32_t g = R32(GPUSTAT), t = clk(c) - t0;
        p++;
        if ((g ^ last) & MASK) { ev[2 * n] = t; ev[2 * n + 1] = g; last = g; if (++n >= VID_MAX) break; }
        if (t > 680000) break;                          /* 1.2 NTSC frames of the system clock (566,120 a frame) */
    }
    polls[0] = p; polls[1] = clk(c) - t0;
    return n;
}

/* ---- the frame at Pre-Boot (v1's records, then v2's) ---- */
static void snap_pre(link_t *l, const uint32_t *cop, const uint32_t *ctx, const uint32_t *sio, const uint32_t *early,
                     const uint32_t *pw, const uint32_t *cd, clk_t *c, const uint32_t *joy, const uint32_t *ist, uint32_t mw) {
    frame_open_m(l, 1, mw);
    rec_words(l, 0x03, 0, cop, 11);                     /* SR CAUSE EPC PRID BADV DCIC BPC BDA BPCM BDAM JDEST: read first */
    rec_words(l, 0x04, 0, ctx, 2);                      /* where the BIOS called from, its stack */
    rec_words(l, 0x10, SIO1_STAT, sio, 4);              /* SIO1: STAT MODE CTRL BAUD, before ours */
    rec_words(l, 0x05, 0, early, 16);                   /* the early reads (crt.s pre_entry) */
    rec_words(l, 0x09, 0, pw, 6);                       /* the power-on / RESET marker */
    rec_words(l, 0x0A, 0, cd, 9);                       /* the CD before any acknowledge */
    rec_bytes(l, 0x06, IDENT_ROM, (const volatile uint8_t *)IDENT_ROM, 64);       /* this image: kind, the runner's sha1 */
    rec_bytes(l, 0x06, 0xBFC00100u, (const volatile uint8_t *)0xBFC00100u, 64);   /* the BIOS's date and maker string */
    rec_bytes(l, 0x06, 0xBFC7FF00u, (const volatile uint8_t *)0xBFC7FF00u, 256);  /* its last 256 bytes (later BIOSes' version text) */
    {   /* the GTE: the BIOS uses none of it before the shell's logo, so these are its reset values (the console fuzzer's ask) */
        uint32_t g[64]; gte_read(g); rec_words(l, 0x07, 0, g, 64);
    }
    {   /* the instruction cache as the BIOS left it (console fuzzer, discriminator, the audit's candidate (c)): per line, word 0
         * read in TAG mode (valid bits, the tag compare against KSEG0 0, leaked code bits), then all 1,024 code words */
        rec_head(l, 0x08, 4, 256, 0x804);
        for (uint32_t i = 0; i < 256; i++) tx32(l, icache_rd(0x80000000u + i * 16, 0x804));
        rec_head(l, 0x08, 4, 1024, 0x800);
        for (uint32_t i = 0; i < 1024; i++) tx32(l, icache_rd(0x80000000u + i * 4, 0x800));
    }
    rec_list(l, RECS, sizeof RECS / sizeof RECS[0], joy, ist);
    rec_list(l, RECS_IO, sizeof RECS_IO / sizeof RECS_IO[0], 0, 0);
    {   uint32_t g[7]; gpu_info(g); rec_words(l, 0x0C, 0, g, 7); }
    {   uint32_t s[9]; spu_twice(s, c); rec_words(l, 0x0B, 0, s, 9); }
    {   /* what code in the chip pays (busvalue's idea 3): 7 bodies x 4 */
        uint32_t t[28]; for (uint32_t k = 0; k < 7; k++) for (uint32_t r = 0; r < 4; r++) t[k * 4 + r] = t2_bracket(k);
        rec_words(l, 0x22, 0, t, 28);
    }
    {   /* the DRAM refresh against Timer 2 (the audit's highest, the fuzzer's, the discriminator's): 4,096 passes, each phase's
         * sum of times (at most 255 passes of ~64: under 65,536) and count */
        uint16_t sum[256]; uint8_t cnt[256];
        for (int i = 0; i < 256; i++) { sum[i] = 0; cnt[i] = 0; }
        refresh_probe(sum, cnt, 4096, (volatile uint32_t *)0xA0000080u);
        rec_head(l, 0x23, 2, 256, 0); for (int i = 0; i < 256; i++) { tx(l, sum[i]); tx(l, sum[i] >> 8); }
        rec_bytes(l, 0x23, 1, cnt, 256);
    }
    {   uint32_t ev[2 * VID_MAX], polls[2]; const uint32_t n = video_trace(ev, c, polls);
        rec_words(l, 0x24, 1, polls, 2); rec_words(l, 0x24, 0, ev, 2 * n); }
    {   uint32_t h[2]; words_hash((const volatile uint32_t *)0xBFC00000u, 0x20000, h); rec_words(l, 0x25, 0xBFC00000u, h, 2); }
    rec_words(l, 0x26, 0, &c->t, 1);                    /* Timer 2's counts from the first clock read to here */
    frame_close(l);
}

/* ---- the cold block: a small frame of what only Pre-Boot sees, kept for a later job (the fuzzer, CD, GPU and discriminator
 * sessions' "keep the cold result"). Written at Pre-Boot to the scratchpad's last 256 bytes, sent and copied at the break to
 * COLD_RAM, where the runner's 'M' reads it (tools/cartsnap.js parses that dump as it parses SIO1). With no bridge at power-on it
 * is the only copy. Its own sum says whether the boot touched it. ---- */
static void cold_write(const uint32_t *cop, const uint32_t *early, const uint32_t *pw, const uint32_t *cd, uint32_t mw) {
    link_t m = { 0, 1, (volatile uint8_t *)COLD_PAD, 0, 256, 0 };
    frame_open_m(&m, 3, mw);
    rec_words(&m, 0x03, 0, cop, 11);
    rec_words(&m, 0x05, 0, early, 16);
    rec_words(&m, 0x09, 0, pw, 6);
    rec_words(&m, 0x0A, 0, cd, 9);
    frame_close(&m);
    while (m.n < 256) m.mem[m.n++] = 0;
}

#if EXTRAS
/* ---- the GameShark's extras, a frame of their own after the core one ---- */

/* The CD drive's cold start (fable-cd's first idea): the status and the interrupt flag polled, a Getstat every ~10 ms, for 1 s;
 * each answer kept with its time (tag 40h: time, then IF | status << 8 | first response byte << 16 | count << 24), each change of
 * the status register's bits 2-4 and 6 too (IF 0: the index bits are ours, and BUSYSTS / RSLRRDY flip with every command - on this
 * core they filled the log in 0.8 s); then the drive's version, 19h 20h (tag 41h). Interrupts acknowledged as they come (IF 1Fh) and
 * I_STAT's bit 2 for the kernel. The BIOS's own CD start follows as on any boot - after this one's commands. */
#define CDLOG_MAX 400
static void cd_ack(void) { R8(CD_IDX) = 1; R8(0x1F801803u) = 0x1F; R8(CD_IDX) = 0; R32(0x1F801070u) = ~0x4u; }
static void cd_coldlog(link_t *l, clk_t *c) {
    uint32_t ev[2 * CDLOG_MAX], n = 0, lastSt = 0xFFFFFFFFu, pending = 0, sent = 0, gets = 0;
    const uint32_t t0 = clk(c);
    uint32_t next = 0;
    for (;;) {
        const uint32_t t = clk(c) - t0;
        if (t > 33868800u || n >= CDLOG_MAX) break;
        const uint32_t st = R8(CD_IDX);
        R8(CD_IDX) = 1; const uint32_t ifl = R8(0x1F801803u) & 0x1F; R8(CD_IDX) = 0;
        if (ifl) {
            uint32_t k = 0, b0 = 0;
            while ((R8(CD_IDX) & 0x20) && k < 16) { const uint32_t b = R8(0x1F801801u); if (!k) b0 = b; k++; }
            ev[2 * n] = t; ev[2 * n + 1] = ifl | (st << 8) | (b0 << 16) | (k << 24); n++;
            cd_ack();
            if ((ifl & 7) == 3 || (ifl & 7) == 5) pending = 0;
        } else if ((st ^ lastSt) & 0x5C) { ev[2 * n] = t; ev[2 * n + 1] = st << 8; n++; }
        lastSt = st;
        if (pending && t - sent > 1693440) pending = 0;    /* no answer in 50 ms: give up on that one */
        if (!pending && t >= next && !(st & 0x80)) { R8(CD_IDX) = 0; R8(0x1F801801u) = 0x01; pending = 1; sent = t; gets++; next = t + 338688; }
    }
    rec_words(l, 0x40, gets, ev, 2 * n);
    /* the version: Test 20h (19h with the parameter 20h) */
    uint32_t v[3] = { 0, 0, 0 };
    for (uint32_t w = 0; (R8(CD_IDX) & 0x80) && w < 20000; w++) {}
    R8(CD_IDX) = 0; R8(0x1F801802u) = 0x20; R8(0x1F801801u) = 0x19;
    const uint32_t ts = clk(c);
    for (;;) {
        R8(CD_IDX) = 1; const uint32_t ifl = R8(0x1F801803u) & 0x1F; R8(CD_IDX) = 0;
        if (ifl) {
            uint32_t k = 0;
            while ((R8(CD_IDX) & 0x20) && k < 8) { v[1 + (k >> 2)] |= (uint32_t)R8(0x1F801801u) << (8 * (k & 3)); k++; }
            v[0] = ifl | (k << 8) | ((clk(c) - ts) << 12 & 0xFFFFF000u);
            cd_ack();
            break;
        }
        if (clk(c) - ts > 3386880) { v[0] = 0xFFFFFFFFu; break; }   /* 100 ms */
    }
    rec_words(l, 0x41, 0, v, 3);
}

/* VRAM at power-on (GPU timing 2's first idea): GP0(C0h) of the whole 1024 x 512, a hash pair per row (crt.s gpuread_hash, the
 * pair folded: b ^ rotate16(a)); then rows 0, 1, 256 and 511's first 64 halfwords raw. This core starts VRAM at zeros, assumed. */
static int vram_read_start(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    for (uint32_t n = 0; !(R32(GPUSTAT) & (1u << 26)); n++) if (n > 20000) return 0;
    R32(GP0) = 0xC0000000u; R32(GP0) = (y << 16) | x; R32(GP0) = (h << 16) | w;
    for (uint32_t n = 0; !(R32(GPUSTAT) & (1u << 27)); n++) if (n > 20000) return 0;
    return 1;
}
static void vram_snap(link_t *l, clk_t *c) {
    uint32_t st[3] = { R32(GPUSTAT), 0, 0 };
    const uint32_t t0 = clk(c);
    st[1] = vram_read_start(0, 0, 1024, 512);
    uint32_t h[512];
    for (uint32_t r = 0; r < 512; r++) {
        uint32_t ab[2] = { 0, 0 };
        if (st[1]) gpuread_hash(512, ab);
        clk(c);                                         /* a row is ~56,000 cycles: inside one Timer 2 wrap */
        h[r] = ab[1] ^ ((ab[0] << 16) | (ab[0] >> 16));
    }
    st[2] = clk(c) - t0;
    rec_words(l, 0x42, 0, st, 3);                       /* GPUSTAT before, the read began (1/0), Timer 2 counts it took */
    rec_words(l, 0x42, 1, h, 512);
    static const uint16_t ROWS[4] = { 0, 1, 256, 511 };
    for (int i = 0; i < 4; i++) {
        uint32_t w[32];
        const int ok = vram_read_start(0, ROWS[i], 64, 1);
        for (int k = 0; k < 32; k++) w[k] = ok ? R32(GPUREAD) : 0;
        rec_words(l, 0x43, ROWS[i], w, 32);
    }
}

/* SPU RAM at power-on (the SPU session's idea 1): DMA4 reads of 512 bytes every 32 KB, sixteen of them, with SPU_DELAY at
 * 220931E1h (spu-dma's stable reads); then the first again at the BIOS's 200931E1h (its unstable reads). The SPU switched on
 * for it (SPUCNT 8000h, the DMA-read mode 30h) and every register put back after. This core starts sound RAM at zeros, assumed. */
static int spu_dma_read(volatile uint32_t *buf, uint32_t spuaddr) {
    R16(0x1F801DA6u) = spuaddr >> 3;
    R16(0x1F801DAAu) = 0x8030;
    for (uint32_t n = 0; (R16(0x1F801DAEu) & 0x30) != 0x30; n++) if (n > 20000) return 0;
    R32(0x1F8010C0u) = (uint32_t)buf & 0x1FFFFFu;
    R32(0x1F8010C4u) = (8u << 16) | 16u;                /* 8 blocks of 16 words: 512 bytes */
    R32(0x1F8010C8u) = 0x01000200u;                     /* to RAM, SyncMode 1, start */
    for (uint32_t n = 0; R32(0x1F8010C8u) & 0x01000000u; n++) if (n > 40000) return 0;
    R16(0x1F801DAAu) = 0x8000;
    for (uint32_t n = 0; (R16(0x1F801DAEu) & 0x30) != 0; n++) if (n > 20000) break;
    return 1;
}
static void spuram_snap(link_t *l) {
    const uint32_t cnt = R16(0x1F801DAAu), xfc = R16(0x1F801DACu), adr = R16(0x1F801DA6u), dly = R32(0x1F801014u);
    const uint32_t dpcr = R32(0x1F8010F0u);
    uint32_t buf0[128];
    volatile uint32_t *buf = (volatile uint32_t *)(((uint32_t)buf0 & 0x1FFFFFFFu) | 0xA0000000u);   /* read back uncached */
    R32(0x1F8010F0u) = dpcr | 0x00080000u;              /* DMA4 on (its priority as the BIOS left it) */
    R16(0x1F801DACu) = 0x0004;                          /* the normal transfer type */
    R16(0x1F801DAAu) = 0x8000;
    for (uint32_t n = 0; (R16(0x1F801DAEu) & 0x3F) != 0; n++) if (n > 20000) break;
    for (int pass = 0; pass < 17; pass++) {
        const uint32_t a = pass < 16 ? (uint32_t)pass * 0x8000u : 0;
        R32(0x1F801014u) = pass < 16 ? 0x220931E1u : 0x200931E1u;
        for (int k = 0; k < 128; k++) buf[k] = 0xDEADBEEFu;   /* a DMA that never wrote shows as this */
        const int ok = spu_dma_read(buf, a);
        rec_head(l, pass < 16 ? 0x44 : 0x45, 4, ok ? 128 : 0, a);
        for (int k = 0; ok && k < 128; k++) tx32(l, buf[k]);
    }
    R32(0x1F801014u) = dly; R16(0x1F801DA6u) = adr; R16(0x1F801DACu) = xfc; R16(0x1F801DAAu) = cnt; R32(0x1F8010F0u) = dpcr;
    R32(0x1F801070u) = ~0x8u;                           /* I_STAT's DMA bit, if the channel raised it */
}
#endif

static uint32_t rd32(const volatile uint8_t *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

#include "modes.inc"
#include "modes2.inc"

/* Pre-Boot (crt.s pre_entry): the snapshot and the cold block, then the break that brings us back once the kernel is up.
 * (v4) With a mode chosen (modes.inc) it also does that mode's work - the CD's passive log or spin-up, a probe, the link burst,
 * the warm-reset test's read-back - and for CART START it stays off SIO1 altogether. The Pre-Boot frame itself is v2's: SIO0 and
 * I_STAT are reported as found, before the pad was read. */
void pre_main(uint32_t bios_ra, uint32_t bios_sp, const uint32_t *early) {
    if (switch_off()) return;
    /* first, before anything here touches them: COP0, SIO1, SIO0 and I_STAT as the BIOS left them */
    uint32_t cop[11], sio[4], ctx[2] = { bios_ra, bios_sp }, pw[6], cd[9];
    cop[0] = MFC0(12); cop[1] = MFC0(13); cop[2] = MFC0(14); cop[3] = MFC0(15); cop[4] = MFC0(8); cop[5] = MFC0(7);
    cop[6] = MFC0(3); cop[7] = MFC0(5); cop[8] = MFC0(11); cop[9] = MFC0(9); cop[10] = MFC0(6);
    sio[0] = R32(SIO1_STAT); sio[1] = R16(SIO1_MODE); sio[2] = R16(SIO1_CTRL); sio[3] = R16(SIO1_BAUD);
    const uint32_t joy[4] = { R32(JOY_STAT), R16(JOY_MODE), R16(JOY_CTRL), R16(JOY_BAUD) };
    const uint32_t ist[2] = { R32(0x1F801070u), R32(0x1F801074u) };
    power_marker(pw);
    uint32_t mode = MODE_NORMAL;
    uint32_t padm = 0;
    { uint32_t pm; if (pad_mask(&pm)) { padm = pm; mode = mode_of_pad(pm); } }
    const uint32_t byPad = mode ? MODE_PADBIT : 0;
    uint32_t tidx = 0;
    if (mode == MODE_START) tidx = start_test_of_pad(padm);
    if (!mode && pw[4] && (pw[2] & 0xFFFFFF00u) == MODE_WORD && (pw[2] & 0xF) < MODE_COUNT) { mode = pw[2] & 0xF; tidx = (pw[2] >> 4) & 0xF; }
    uint32_t dbl = 0;   /* (v5) 1: an uploaded program is to follow at the break (CART START test 4, taken from the DB-25) */
#if EXTRAS
    if (!mode && comms_present()) {   /* the PC on the DB-25 may name the mode (and the test) instead of a pad or a RAM word */
        uint32_t arg = 0;
        const uint32_t kind = db_boot_cmd(&arg);
        if (kind == 0xB1 && (arg & 0xF) < MODE_COUNT) { mode = arg & 0xF; tidx = (arg >> 4) & 7; }
        else if (kind == 0xB2) { mode = MODE_START; tidx = 4; dbl = 1; }
    }
#endif
#if !EXTRAS
    if (mode == MODE_EXPWIN || mode == MODE_K902 || mode == MODE_CLOCK) mode = MODE_NORMAL;   /* the Power Replay's 128 KB holds neither program, and it has no comms port to mark on */
#endif
    if (mode == MODE_EXPWIN && !byPad) mode = MODE_NORMAL;   /* the bus-error test can freeze a console: only a hand on the pad starts it */
    const uint32_t mw = mode | byPad | (tidx << 16) | (dbl << 20) | (pw[4] << 24);
    if (mode == MODE_CDNONE) { for (int i = 0; i < 9; i++) cd[i] = 0; cd[0] = cd[3] = R8(CD_IDX); }   /* no index write: the status only */
    else cd_capture(cd);
    clk_t c; clk_start(&c);
    uint32_t ev[2 * CDEV_MAX], evn = 0;
    if (mode == MODE_CDNONE) evn = cd_passive(ev, &c);   /* the 5 s start here, before anything is sent */
    int host = 0, db = 0;
#if EXTRAS
    uint32_t dbq = 0, dbn = 0, dbq2 = 0;   /* the DBLINK record: 32 reads of STB before anything is sent, the polls it took to see STB, 32 reads after */
    if (mode != MODE_START) {   /* a PC on the DB-25 (STB high: the Pico presents a byte whenever it is idle), 5 ms to see it */
        const uint32_t d0 = clk(&c);
        for (uint32_t i = 0; i < 32; i++) dbq |= (R8(COMMS_STB) & 1u) << i;
        while (clk(&c) - d0 < 169344u) { dbn++; if (comms_present()) { db = 1; break; } }
        for (uint32_t i = 0; i < 32; i++) dbq2 |= (R8(COMMS_STB) & 1u) << i;
    }
#endif
    if (mode != MODE_START) {
        /* SIO1 up: reset, 8N1 MUL16, 115,200, the transmitter on; RTS and DTR left off (the bridge Pico's port arms SOCKET on
         * TXD idling high with the console's RTS / DTR low: pico-serial/pioport.c) */
        R16(SIO1_CTRL) = 0x0040; R16(SIO1_MODE) = 0x004E; R16(SIO1_BAUD) = 18; R16(SIO1_CTRL) = 0x0001;
        /* CTS from the bridge (its host's RTS) before anything goes: 1.5 s of Timer 2, then no snapshot - no bridge there. (v1 counted
         * 300,000 passes, ~1.5 s; v2's pass, with its clock, took ~4.4 s on this core: so a time, not a count) */
        host = 1;
        while (!(R16(SIO1_STAT) & 1)) if (clk(&c) > 50803200u) { host = 0; break; }
    }
    if (host || db) {
        link_t l = { 0, 1, 0, 0, 0, &c, db, !host };
        if (mode == MODE_LINESIG && host) line_signature(&l, &c);
        snap_pre(&l, cop, ctx, sio, early, pw, cd, &c, joy, ist, mw);   /* reads the whole scratchpad before cold_write takes its end */
#if EXTRAS
        if (mode == MODE_NORMAL || mode == MODE_NODRAWS || mode == MODE_LINESIG || mode == MODE_LINK || mode == MODE_WARM) {
            link_t x = { 0, 1, 0, 0, 0, &c, db, !host };
            frame_open_m(&x, 0x11, mw);
            {   const uint32_t dl[8] = { (uint32_t)db, dbq, dbn, dbq2, l.stbpost, l.stbmax, l.nack, (uint32_t)l.db };   /* DBLINK: is STB (1F020010h bit 0) seen, and when - README "The DB-25 pipe" */
                rec_words(&x, 0x5B, 0, dl, 8); }
            hang_rec(&x, 0, 0);   /* (v5) what a wedge left in RAM: the host's breadcrumb and the case code at 80100000h (a RESET keeps RAM) */
            cd_coldlog(&x, &c);
            vram_snap(&x, &c);
            spuram_snap(&x);
            frame_close(&x);
            tx_drain(&x);
        } else tx_drain(&l);
#else
        if (host && (mode == MODE_NORMAL || mode == MODE_NODRAWS || mode == MODE_LINESIG || mode == MODE_LINK || mode == MODE_WARM)) {
            /* THE POWER REPLAY'S EXTRAS FRAME (the next image; the console fuzzer's ask through main: the 5501-u2 has no DB-25): stage 11h with the hang record alone - the host's breadcrumb and step word and the
             * case's first 64 words at 80100000h, what a RESET left in RAM - over SIO1 */
            link_t x = { 0, 1, 0, 0, 0, &c, 0, 0 };
            frame_open_m(&x, 0x11, mw);
            hang_rec(&x, 0, 0);
            frame_close(&x);
            tx_drain(&x);
        } else tx_drain(&l);
#endif
    }
    /* the mode's own work; its frame goes out if the bridge is there, and its words are kept in the scratchpad for the break */
    {
        link_t x = { 0, host || db, 0, 0, 0, &c, db, !host };
        if (mode == MODE_CDNONE) {
            frame_open_m(&x, 0x12, mw); rec_words(&x, 0x52, 0, ev, 2 * evn); frame_close(&x);
            const uint32_t h[2] = { 0x12, evn }; mode_save(0, h, 2); mode_save(8, ev, 2 * evn);
        } else if (mode == MODE_CDSPIN) {
            evn = cd_spinup(ev, &c);
            frame_open_m(&x, 0x13, mw); rec_words(&x, 0x53, pw[4], ev, 2 * evn); frame_close(&x);
            const uint32_t h[2] = { 0x13, evn }; mode_save(0, h, 2); mode_save(8, ev, 2 * evn);
        } else if (mode == MODE_PROBE_RAM || mode == MODE_PROBE_CART) probe_run(&x, mode == MODE_PROBE_CART, &c, mw);
        else if (mode == MODE_LINK && host) { x.db = 0; link_modes(&x, &c); }   /* the SIO1 link's own test: not the DB-25 */
#if EXTRAS
        else if (mode == MODE_K902) k902_run(&x, mw);
#endif
        else if (mode != MODE_START && pw[4] == 3) warm_frame(&x, 0x17, mw);   /* a RESET that found the planted patterns */
        tx_drain(&x);
    }
    cold_write(cop, early, pw, cd, mw);
#if EXTRAS
    if (db) {   /* the cold block, out the DB-25 too: the second copy of what only Pre-Boot sees */
        link_t d = { 0, 1, 0, 0, 0, &c, 1, 1 };
        for (uint32_t i = 0; i < 256 && d.ok; i++) tx(&d, R8(COLD_PAD + i));
    }
#endif
    R32(0x80000040u) = 0x3C1ABF00u;                     /* lui  k0, BF00h: the header's word 0 is j brk_entry (crt.s) */
    R32(0x80000044u) = 0x03400008u;                     /* jr   k0 */
    R32(0x80000048u) = 0;                               /* nop (the mode word's place: consumed) */
    R32(0x8000004Cu) = (MARK_HI << 16) | (pw[5] & 0xFFFF);   /* the marker: this boot's count, for the next boot to find */
    MTC0(5, 0); MTC0(9, 0);                             /* BDA, BDAM: no hook (a soft reset keeps COP0: a v3 hook's tag must not survive it) */
    MTC0(3, SHELL_ENTRY);                               /* BPC: break on executing the shell's entry */
    MTC0(11, 0xFFFFFFFFu);                              /* BPCM: that address exactly */
    MTC0(7, 0xE1800000u);                               /* DCIC: master, kernel and user mode, execute break, debug on (GameShark 2.2's value) */
}


/* The frame at the shell break (the discriminator's "a second snapshot at the shell break, the state a test starts from"): COP0,
 * the shell's registers, the early reads again, the kernel's I-cache before this ROM's FlushCache, the GTE (did the boot touch
 * it?), the registers the kernel set, the scratchpad, and the cold block from Pre-Boot. Only if the bridge is still there. */
static void snap_brk(const uint32_t *regs, int db) {
    if (!(R16(SIO1_STAT) & 1) && !db) return;           /* no CTS now: no bridge (the cold block waits in RAM for a job) */
    uint32_t e[8];
    e[0] = R32(0x1F801820u);                            /* the latch: after the kernel's last RAM read */
    e[1] = R16(0x1F801100u); e[2] = R16(0x1F801110u); e[3] = R16(T2_COUNT); e[4] = R32(GPUSTAT); e[5] = R8(CD_IDX);
    e[6] = regs[30]; e[7] = regs[31];                   /* k1, the shell's sp */
    uint32_t cop[11];
    cop[0] = MFC0(12); cop[1] = MFC0(13); cop[2] = MFC0(14); cop[3] = MFC0(15); cop[4] = MFC0(8); cop[5] = MFC0(7);
    cop[6] = MFC0(3); cop[7] = MFC0(5); cop[8] = MFC0(11); cop[9] = MFC0(9); cop[10] = MFC0(6);
    link_t l = { 0, 1, 0, 0, 0, 0, db, !(R16(SIO1_STAT) & 1) };
    frame_open(&l, 2);
    rec_words(&l, 0x03, 0, cop, 11);
    rec_words(&l, 0x27, 0, e, 8);
    rec_words(&l, 0x28, 0, regs, 32);                   /* the shell entry's registers: $1-$25, gp, fp, ra, hi, lo, k1, sp */
    {   uint32_t g[64]; gte_read(g); rec_words(&l, 0x07, 0, g, 64); }
    rec_head(&l, 0x08, 4, 256, 0x804);
    for (uint32_t i = 0; i < 256; i++) tx32(&l, icache_rd(0x80000000u + i * 16, 0x804));
    rec_head(&l, 0x08, 4, 1024, 0x800);
    for (uint32_t i = 0; i < 1024; i++) tx32(&l, icache_rd(0x80000000u + i * 4, 0x800));
    rec_list(&l, RECS_BRK, sizeof RECS_BRK / sizeof RECS_BRK[0], 0, 0);
    frame_close(&l);
    tx_drain(&l);
}

/* ==== v3: MID-GAME HOOKS (wanted here, 2026-11-17) ====
 * The shell-entry break's own mechanism, armed for a PC inside a running game: COP0 breaks on executing T for the Nth time,
 * the cart sends a STATE FRAME (stage 4) over SIO1, serves the PC's memory requests, and returns to the game with every register
 * as it was (crt.s brk_entry saves and restores all but k0, which the debug-vector stub needs, as the kernel's own handler does).
 *
 * ARMING: at the shell break, with the bridge there, the cart asks "AEARM?\n" and waits 0.4 s. The PC answers 'A', T, N (two
 * words): the cart arms, says "AEARMED\n", and returns to the shell, so the BIOS boots the disc; no runner. No answer: the runner,
 * as v2. The arm lives in COP0 alone: BPC the address, BDA the hits still to pass (and, v4, N), BDAM HOOK_TAG | the hit index << 12 | the
 * phase. The data-break enables stay off (DCIC E1800000h), so BDA and BDAM are free storage. Not RAM 40h-4Fh or high RAM: the
 * debug stub and the marker fill the first, and a game owns the rest.
 *
 * COUNTING WITHOUT LOOPING: returning to T with the break on T would break again at once. So a pass at T moves the break to
 * T + 4 (phase 1), and the break there moves it back (phase 0): two debug exceptions a pass. T must therefore not be a branch or
 * a jump (T + 4 would be its delay slot) and must not sit in a delay slot (CAUSE.BD): either way the hook disarms itself and
 * says so in the frame. The game's time is the cost: the hook stops it for the frame and the PC's requests, with interrupts off;
 * the state at T is exact, what follows is shifted. The emulator runs the same cart code, so its frame is taken the same way.
 *
 * THE PC'S REQUESTS after "AEHOOK?\n" (each within 2 s, or the hook disarms and the game goes on):
 *   'M' addr len   a frame (stage 5) with that memory, in words: RAM (any mirror), the scratchpad or the BIOS ROM only
 *   'A' T N        arm the next hook and go on (T may be this address: it is stepped past first)
 *   'G'            disarm and go on
 */
static void hk_set(uint32_t bpc, uint32_t left, uint32_t bdam) { MTC0(3, bpc); MTC0(5, left); MTC0(9, bdam); MTC0(11, 0xFFFFFFFFu); MTC0(7, 0xE1800000u); }
static void hk_off(void) { MTC0(7, 0); MTC0(9, 0); MTC0(5, 0); MTC0(3, 0); }
static int is_branch(uint32_t op) {                     /* any instruction with a delay slot */
    const uint32_t o = op >> 26;
    if (o == 0) { const uint32_t f = op & 0x3F; return f == 8 || f == 9; }   /* jr, jalr */
    return o == 1 || (o >= 2 && o <= 7) || ((o & 0x3C) == 0x10 && ((op >> 21) & 0x1F) == 8);   /* bcond, j jal beq bne blez bgtz, bcNf/t */
}
/* (v4) THE SERIES: BDA packs the passes left (low 16 bits) over the reload N (high 16); BDAM is HOOK_TAG (8) | the hit index (12, bits 12-23) |
 * the hits still to come after this one (11, bits 1-11) | the stepped-past phase (bit 0). A hit with hits to come sends its frame, re-arms
 * itself for N more passes and lets the game go: no PC round trip, so a series is one frame a pass-count of T, K of them. */
#define HK_PACK(n, left) ((((n) & 0xFFFFu) << 16) | ((left) & 0xFFFFu))
static void hk_arm(uint32_t t, uint32_t n, uint32_t k, uint32_t hit, uint32_t here, uint32_t dbonly) {
    if (!n || n > 0xFFFF || k > 0x7FF || (t & 3) || (t == here && is_branch(R32(t)))) { hk_off(); return; }   /* a branch cannot be stepped past */
    const uint32_t tag = HOOK_TAG | ((hit & 0x7FFu) << 12) | (k << 1) | (dbonly << 23);   /* (v5) bit 23: the frames go out the DB-25 ONLY - the hit index is 11 bits, 2,047 at most */
    if (t == here) hk_set(t + 4, HK_PACK(n, n), tag | 1);          /* stepped past this address first, the count kept */
    else hk_set(t, HK_PACK(n, n), tag);
}
static int rx(clk_t *c, uint32_t limit) {                /* a byte from the PC, or -1 after `limit` Timer 2 counts */
    const uint32_t t0 = clk(c);
    while (!(R16(SIO1_STAT) & 2)) if (clk(c) - t0 > limit) return -1;
    return R8(SIO1_DATA);
}
static int rx32(clk_t *c, uint32_t limit, uint32_t *v) {
    uint32_t w = 0;
    for (int k = 0; k < 4; k++) { const int b = rx(c, limit); if (b < 0) return 0; w |= (uint32_t)b << (8 * k); }
    *v = w; return 1;
}
static void sio1_mine(void) { R16(SIO1_CTRL) = 0x0040; R16(SIO1_MODE) = 0x004E; R16(SIO1_BAUD) = 18; R16(SIO1_CTRL) = 0x0027; }   /* the runner's: TX, RX, DTR, RTS */
static int mem_ok(uint32_t a, uint32_t len) {            /* only memory a read cannot disturb */
    const uint32_t p = a & 0x1FFFFFFFu, e = p + len;
    if (len == 0 || len > 0x200000 || (a & 3) || (len & 3) || e < p) return 0;
    return e <= 0x00800000u || (p >= 0x1F800000u && e <= 0x1F800400u) || (p >= 0x1FC00000u && e <= 0x1FC80000u);
}
static const rec_t RECS_HOOK[] = {   /* registers a read leaves alone: no timer mode (a read clears its reached bits), no SPU FIFO */
    { 0x01, 4, 9, 0x1F801000u }, { 0x01, 4, 1, 0x1F801060u }, { 0x02, 4, 1, 0xFFFE0130u },
    { 0x12, 4, 2, 0x1F801070u }, { 0x13, 4, 32, 0x1F801080u },
    { 0x14, 4, 1, 0x1F801100u }, { 0x14, 4, 1, 0x1F801108u }, { 0x14, 4, 1, 0x1F801110u }, { 0x14, 4, 1, 0x1F801118u },
    { 0x14, 4, 1, 0x1F801120u }, { 0x14, 4, 1, 0x1F801128u },
    { 0x15, 1, 1, 0x1F801800u }, { 0x16, 4, 1, 0x1F801814u }, { 0x17, 4, 1, 0x1F801824u },
    { 0x18, 2, 212, 0x1F801C00u }, { 0x18, 2, 299, 0x1F801DAAu },
    { 0x21, 4, 256, 0x1F800000u },
};
static uint32_t hook_main(const uint32_t *regs) {
    const uint32_t bdam = MFC0(9), bpc = MFC0(3), bda = MFC0(5), epc = MFC0(14), cause = MFC0(13);
    const uint32_t left = bda & 0xFFFF, nrel = bda >> 16, kleft = (bdam >> 1) & 0x7FF;
    const uint32_t phase = bdam & 1, hit = (bdam >> 12) & 0x7FF, dbonly = (bdam >> 23) & 1, t = phase ? bpc - 4 : bpc;
    if (phase) { hk_set(t, bda, bdam & ~1u); return 0; }          /* stepped past T: the break back on T */
    /* a pass, not yet the one: step past T. Only a pass needs T + 4 to follow T: the hit itself may be a branch (Ridge Racer's
     * entry, 80040004h, is one - this core, cartemu hook, 2026-11-17) or in a delay slot */
    uint32_t why = 0;
    if (left > 1) {
        if (cause & 0x80000000u) why = 1;                           /* T in a delay slot: T + 4 never comes */
        else if (is_branch(R32(t))) why = 2;                        /* T a branch: T + 4 is its delay slot */
        if (!why) { hk_set(t + 4, HK_PACK(nrel, left - 1), bdam | 1); return 0; }
    }
    /* THE HIT: the state frame. SIO1 ours for it, put back after. */
    const uint32_t sm = R16(SIO1_MODE), sc = R16(SIO1_CTRL), sb = R16(SIO1_BAUD);
    if (!dbonly && (sm != 0x4E || sb != 18 || (sc & 0x27) != 0x27)) sio1_mine();
    clk_t c; clk_start(&c);
#if EXTRAS
    const int db = comms_present();                                 /* the DB-25's PC, if one is on it: the frame goes out there too */
#else
    const int db = 0;
#endif
    link_t l = { 0, 1, 0, 0, 0, &c, db, dbonly ? 1 : 0 };            /* (v5) a DB-only series never touches SIO1: a game frame's worth of state in a few ms, not the 87 us a byte */
    if (dbonly && !db) l.ok = 0;                                    /* nobody on the DB-25: nothing to send, the game goes on */
    frame_open(&l, 4);
    {   const uint32_t h[10] = { t, epc, cause, MFC0(12), left, bdam, hit + 1, why, nrel, kleft };
        rec_words(&l, 0x29, 0, h, 10); }                            /* T, EPC, CAUSE, SR, passes left, BDAM, which hit this is, why disarmed, N, hits to come */
    rec_words(&l, 0x28, 0, regs, 32);                               /* the game's registers at T (k0 is the stub's) */
    {   uint32_t cop[11];
        cop[0] = MFC0(12); cop[1] = cause; cop[2] = epc; cop[3] = MFC0(15); cop[4] = MFC0(8); cop[5] = MFC0(7);
        cop[6] = bpc; cop[7] = left; cop[8] = MFC0(11); cop[9] = bdam; cop[10] = MFC0(6);
        rec_words(&l, 0x03, 0, cop, 11); }
    {   uint32_t g[64]; gte_read(g); rec_words(&l, 0x07, 0, g, 64); }
    {   uint32_t cd[3]; const uint32_t st = R8(CD_IDX);             /* the CD's status, IF and IE - its FIFO left to the game */
        R8(CD_IDX) = 1; cd[1] = R8(0x1F801803u); R8(CD_IDX) = 0; cd[2] = R8(0x1F801803u); R8(CD_IDX) = st & 3; cd[0] = st;
        rec_words(&l, 0x2A, 0, cd, 3); }
    rec_list(&l, RECS_HOOK, sizeof RECS_HOOK / sizeof RECS_HOOK[0], 0, 0);
    rec_head(&l, 0x08, 4, 256, 0x804);                              /* the game's I-cache: each line's valid bits (TAG mode) */
    for (uint32_t i = 0; i < 256; i++) tx32(&l, icache_rd(0x80000000u + i * 16, 0x804));
#if EXTRAS
    hang_rec(&l, epc, 1);                                           /* (v5) the host's breadcrumb, the instructions around EPC, the timers' modes, the case code at 80100000h */
#endif
    frame_close(&l);
    if (dbonly) {                                                   /* (v5) a DB-only series: re-armed, or done - no PC round trip over SIO1 either way */
        if (kleft && !why) hk_arm(t, nrel, kleft - 1, hit + 1, epc, 1); else hk_off();
        return 0;
    }
    if (kleft && !why) {                                            /* (v4) a series: the next hit armed, the game goes on */
        tx_drain(&l);
        hk_arm(t, nrel, kleft - 1, hit + 1, epc, 0);
        R16(SIO1_MODE) = sm; R16(SIO1_BAUD) = sb; R16(SIO1_CTRL) = sc;
        return 0;
    }
    txs(&l, "AEHOOK?\n");
    tx_drain(&l);
    while (R16(SIO1_STAT) & 2) (void)R8(SIO1_DATA);                 /* nothing stale */
    uint32_t done = 0;
    while (!done) {
        const int cmd = rx(&c, 67737600u);                          /* 2 s */
        uint32_t a, n;
        if (cmd == 'M' && rx32(&c, 3386880, &a) && rx32(&c, 3386880, &n)) {
            link_t m = { 0, 1, 0, 0, 0, &c };
            frame_open(&m, 5);
            const int ok = mem_ok(a, n);
            const uint32_t base = (a & 0x1FFFFFFFu) >= 0x1F800000u && (a & 0x1FFFFFFFu) < 0x1F800400u ? (a & 0x1FFFFFFFu) : ((a & 0x1FFFFFFFu) | 0xA0000000u);
            for (uint32_t o = 0; ok && o < n; o += 0x4000) {        /* a record holds 4,096 words */
                const uint32_t k = (n - o) > 0x4000 ? 0x1000 : (n - o) >> 2;
                rec_head(&m, 0x51, 4, k, a + o);
                for (uint32_t i = 0; i < k; i++) tx32(&m, R32(base + o + 4 * i));
            }
            if (!ok) rec_head(&m, 0x51, 4, 0, a);                   /* refused: an empty record at the address */
            frame_close(&m); tx_drain(&m);
        } else if ((cmd == 'A' || cmd == 'S') && rx32(&c, 3386880, &a) && rx32(&c, 3386880, &n)) {
            uint32_t k = 0;
            if (cmd == 'S' && !rx32(&c, 3386880, &k)) k = 0;         /* 'S' T N K: K more hits, each N passes after the last */
            hk_arm(a, n, k, hit + 1, epc, 0); txs(&l, "AEARMED\n"); tx_drain(&l); done = 1;
        } else { hk_off(); if (cmd == 'G') { txs(&l, "AEGO\n"); tx_drain(&l); } done = 1; }   /* 'G', a timeout or garbage */
    }
    R16(SIO1_MODE) = sm; R16(SIO1_BAUD) = sb; R16(SIO1_CTRL) = sc;
    return 0;
}

/* At the shell break, the bridge there: does the PC want a game hooked (above)? 1 = armed: boot on to the disc. */
static int arm_ask(void) {
    if (!(R16(SIO1_STAT) & 1)) return 0;
    sio1_mine();
    clk_t c; clk_start(&c);
    link_t l = { 0, 1, 0, 0, 0, &c };
    while (R16(SIO1_STAT) & 2) (void)R8(SIO1_DATA);
    txs(&l, "AEARM?\n"); tx_drain(&l);
    const int cmd = rx(&c, 13547520u);                              /* 0.4 s */
    uint32_t t, n, k = 0;
    if ((cmd != 'A' && cmd != 'S' && cmd != 'D') || !rx32(&c, 3386880, &t) || !rx32(&c, 3386880, &n) || !n || n > 0xFFFF || (t & 3)) return 0;
    if ((cmd == 'S' || cmd == 'D') && (!rx32(&c, 3386880, &k) || k > 0x7FF)) return 0;
    hk_set(t, HK_PACK(n, n), HOOK_TAG | (k << 1) | (cmd == 'D' ? 1u << 23 : 0u));   /* 'D' (v5): a series whose frames go out the DB-25 only */
    txs(&l, "AEARMED\n"); tx_drain(&l);
    return 1;
}

/* The cold block's mode word, if the block is whole (its own byte sum: the boot's scratchpad use may have touched it) */
static int cold_mode(uint32_t *mw) {
    const volatile uint8_t *p = (const volatile uint8_t *)COLD_PAD;
    static const char M[] = "AESNAP01";
    for (int i = 0; i < 8; i++) if (p[i] != (uint8_t)M[i]) return 0;
    uint32_t sum = 0, i = 8;
    while (i < 248 && p[i] != 0xFF) {
        const uint32_t n = 8 + p[i + 1] * (p[i + 2] | (p[i + 3] << 8));
        if (i + n >= 250) return 0;
        for (uint32_t k = 0; k < n; k++) sum += p[i + k];
        i += n;
    }
    if (p[i] != 0xFF || p[8] != 0x0F) return 0;
    sum += 0xFF;
    if (rd32(p + i + 1) != sum) return 0;
    *mw = rd32(p + 8 + 8 + 12);                         /* the STAGE record's word 3 */
    return 1;
}

/* The break (crt.s brk_entry): 0 = return to where it broke; 1 = the runner is in RAM, start it (out[]). Two breaks come here:
 * the shell's entry (v1), and from v3 a mid-game hook (BDAM's tag says which). (v4) The boot's mode is the cold block's. */
int brk_main(uint32_t *out, const uint32_t *regs) {
    if ((MFC0(9) & 0xFF000000u) == HOOK_TAG) { if (switch_off()) { hk_off(); return 0; } return hook_main(regs); }
    if (switch_off()) return 0;
    uint32_t mw = 0;
    const int cv = cold_mode(&mw);
    const uint32_t mode = cv ? (mw & 0xFF) : MODE_NORMAL, byPad = cv ? (mw & MODE_PADBIT) : 0;
    if (!byPad && pad_held()) return 0;                 /* the escape: L1 + R1 held (modes.inc ESC_COMBO; a mode the pad chose is held ~4 s after) */
    int db = 0;
#if EXTRAS
    db = mode != MODE_START && comms_present();
#endif
    if (mode != MODE_START) snap_brk(regs, db);
    link_t x = { 0, ((R16(SIO1_STAT) & 1) || db) ? 1 : 0, 0, 0, 0, 0, db, !(R16(SIO1_STAT) & 1) };
    if (mode == MODE_WARM) {
        sio1_mine();
        clk_t c; clk_start(&c);
        warm_plant(&x, &c, mw, R32(0xA000004Cu) & 0xFFFF);
    }
    if (mode != MODE_START && arm_ask()) return 0;      /* a game to hook: the BIOS boots the disc, no runner */
    {   /* the cold block from the scratchpad to RAM, for the runner's 'M' (the scratchpad is the runner's and the tests' after this) */
        volatile uint32_t *s = (volatile uint32_t *)COLD_PAD, *d = (volatile uint32_t *)COLD_RAM;
        for (int i = 0; i < 64; i++) d[i] = s[i];
        volatile uint32_t *ms = (volatile uint32_t *)SAVE_PAD, *md = (volatile uint32_t *)SAVE_RAM;   /* and the mode's results */
        for (uint32_t i = 0; i < SAVE_MAX / 4; i++) md[i] = ms[i];
    }
    if (mode == MODE_EXPWIN) { if (x.ok) sio1_mine(); expwin_run(&x, mw); if (x.ok) tx_drain(&x); }
#if EXTRAS
    if (mode == MODE_CLOCK) { if (x.ok) sio1_mine(); clock_run(&x, mw); if (x.ok) tx_drain(&x); }
#endif
#if EXTRAS
    if (mode == MODE_START && ((mw >> 20) & 1)) dbload_run();   /* (v5) test 4's program comes over the DB-25 first */
#endif
    if (mode == MODE_START || mode == MODE_STARTCOLD) { if (x.ok && mode == MODE_STARTCOLD) sio1_mine(); start_run(&x, regs, mw, mode == MODE_STARTCOLD); if (x.ok) tx_drain(&x); }
    if (mode == MODE_NORMAL) { if (x.ok) sio1_mine(); run_draws(&x, mw); if (x.ok) tx_drain(&x); }
    uint32_t ra_, rs_;
    if (!pl_find(PL_ID('R', 'U', 'N', 'R'), &ra_, &rs_)) return 0;                  /* no runner in this image: boot on */
    const volatile uint8_t *x_ = (const volatile uint8_t *)ra_;                     /* tools/cartbuild.js: hwtests/build/runner.exe, a PS-X EXE */
    static const char MAGIC[] = "PS-X EXE";
    for (int i = 0; i < 8; i++) if (x_[i] != (uint8_t)MAGIC[i]) return 0;         /* no runner in this image: boot on */
    const uint32_t pc0 = rd32(x_ + 0x10), gp0 = rd32(x_ + 0x14), t_addr = rd32(x_ + 0x18), t_size = rd32(x_ + 0x1C);
    const uint32_t b_addr = rd32(x_ + 0x28), b_size = rd32(x_ + 0x2C), s_addr = rd32(x_ + 0x30), s_size = rd32(x_ + 0x34);
    if (t_size > 0x18000 || (t_addr & 3) || (t_size & 3)) return 0;                 /* not something this cart holds */
    volatile uint32_t *d = (volatile uint32_t *)t_addr;
    /* COPY CHECKED (2026-11-25, this GameShark did not show up in the 1001 until its
     * contacts were cleaned): every unexplained SCPH-1000 failure reached the break and then had no working runner (boots 6-7, both
     * CART START hangs: our logs The runner's text is read back from the cart and compared
     * with the copy, copied again if they differ (3 tries at most), and the tries go into this boot's PADREC slot (bits 4-7; bit 9 if
     * still different) - a flaky contact survived and named, the cart or the console told apart by where the count rises. */
    uint32_t tries = 0, badw;
    do {
        for (uint32_t i = 0; i < t_size; i += 4) d[i >> 2] = rd32(x_ + 0x800 + i);
        badw = 0;
        for (uint32_t i = 0; i < t_size; i += 4) if (d[i >> 2] != rd32(x_ + 0x800 + i)) badw++;
    } while (badw && ++tries < 3);
    padrec_note((tries & 0xF) << 4 | (badw ? 0x200u : 0));
    volatile uint32_t *z = (volatile uint32_t *)b_addr;
    for (uint32_t i = 0; b_addr && i < b_size; i += 4) z[i >> 2] = 0;
    flush_icache();
    out[0] = pc0;
    out[1] = s_addr ? s_addr + s_size : 0x801FFF00u;                                 /* the kernel's Exec default */
    out[2] = gp0;
    return 1;
}
