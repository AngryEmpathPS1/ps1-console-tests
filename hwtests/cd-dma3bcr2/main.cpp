/*
 * cdrom/cd-dma3bcr2 - what holds a CHOPPED DMA3 out of the CD back, read from its BCR: instruction line fills, a memory-control store, CD
 * register reads (2026-12-13, the CD session; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3bcr showed on the SCPH-7001 that a chopped DMA3's BCR and MADR count while it runs, and that the pace of its pieces
 * (1-32 words, CPU windows of 1-128 cycles) under a cached register loop, uncached RAM reads or CD status reads is the one an emulator
 * with 24-cycle words, the CPU window + 5 between pieces gives (2,854 of 2,880 counts). But the fuzz scoreboard's r3 900014-308, read
 * through its register hash in variants on the same console (modelscore try): its BCR read after a 22-word DMA3 (1-word pieces, 1-cycle
 * windows) reads 3 words MORE still to go than that emulator when the case's code comes from RAM (cold), the same when it comes from the
 * cache (warm) - with or without the op's three CD register reads and its SPU_DELAY store; and the store, which the emulator charges
 * ~30 cycles, costs the console nothing. So: does a cold line fill hold the pieces back longer than the pace allows, and does a store to
 * a memory-control register wait for the DMA at all.
 *
 * WHAT IT DOES. The fuzz host's load (hwtests/fuzz-all main.cpp cdLoad), so a sector waits in the data FIFO, the drive paused. Then rows:
 * MADR, BCR 32, CHCR stored, a body, BCR and MADR read, Timer 2 (system clock) read; CHCR polled until Busy clears (bounded), the time
 * read again. Bodies:
 *   F0 F16 F32 F64 F128  N nops in a straight line - after the BIOS FlushCache (C: cold, N/4 line fills) and again straight after (W: warm)
 *   S   16 nops (warm), a store of SPU_DELAY's own value (1F801014h), 16 nops        S0: the same without the store
 *   R   the fuzz op's three CD register 3 reads (lb / lbu / lb 1F801803h, nops between, as r3 900014-308's op 20), 16 nops (warm)
 * CHCR 11000100h (1-word pieces, 1-cycle windows), 11400100h (1 / 16), 11220100h (4 / 4), 11040100h (16 / 1), 11000000h (not chopped).
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "<chcr> <body>: left/moved/t end" - words BCR says are still to go, words MADR says moved, cycles from before the
 * CHCR store to after the reads, and to Busy seen clear. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3bcr2 --disc --ntsc --settle=600 --frames=6000 --quiet=4000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;
static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t v) { idx(0); *CD2 = v; }
static uint8_t bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { uint16_t t = readTimer(2); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint8_t waitInt(uint32_t limit) {
    const uint32_t t0 = now();
    for (;;) {
        uint8_t f = irqFlag();
        if (f == 1 || f == 4) f = irqFlag();
        if (f) return f;
        if (now() - t0 > limit) return 0;
    }
}
static uint8_t cmd(uint8_t c, const uint8_t *p, int np, uint32_t limit = 3386880) {
    idx(0); for (int i = 0; i < np; i++) param(p[i]);
    idx(0); *CD1 = c;
    const uint8_t f = waitInt(limit);
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    return f;
}
static uint32_t load(uint32_t lba) {
    const uint32_t a = lba + 150; const uint8_t loc[3] = { bcd(a / 4500), bcd((a / 75) % 60), bcd(a % 75) };
    if (cmd(0x02, loc, 3) != 3) return 1;
    if (cmd(0x06, 0, 0) != 3) return 2;
    if (waitInt(135476000u) != 1) return 3;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0); *CD3 = 0x00; *CD3 = 0x80;
    if (cmd(0x09, 0, 0) != 3) return 4;
    if (waitInt(67738000u) != 2) return 5;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0);
    return (*CD0 & 0x40) ? 0 : 6;
}

extern "C" void bc_flush(void);
__asm__(".set push\n.set noreorder\n.global bc_flush\nbc_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache

static uint32_t buf[64];
struct Row { uint8_t left, moved; uint16_t t, end; };
#define T2 0x1F801120u
#define REP4(x) x x x x
#define REP16(x) REP4(REP4(x))
#define NOP "nop\n"

/* one row: everything from the CHCR store to the reads in one asm block, so the compiler adds nothing between */
#define ROWFN(NAME, BODY) \
    static __attribute__((noinline, aligned(16))) void NAME(uint32_t ch, Row *r) { \
        const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF; \
        write32(0x1F8010B0, dst); write32(0x1F8010B4, 32); \
        uint32_t s, e, bcr, madr; \
        __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n lhu %0, 0x1120($t8)\n sw %4, 0x10B8($t8)\n" BODY \
                         " lw %2, 0x10B4($t8)\n lw %3, 0x10B0($t8)\n lhu %1, 0x1120($t8)\n nop\n .set reorder\n" \
                         : "=&r"(s), "=&r"(e), "=&r"(bcr), "=&r"(madr) : "r"(ch) : "t8", "t9", "v1", "memory"); \
        for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { } \
        const uint16_t f = *(volatile uint16_t *)T2; \
        r->left = (uint8_t)(bcr & 0xFF); r->moved = (uint8_t)(((madr & 0xFFFFFF) - dst) >> 2); \
        r->t = (uint16_t)(e - s); r->end = (uint16_t)(f - s); \
    }
ROWFN(rF0, "")
ROWFN(rF16, REP16(NOP))
ROWFN(rF32, REP16(NOP) REP16(NOP))
ROWFN(rF64, REP4(REP16(NOP)))
ROWFN(rF128, REP4(REP16(NOP)) REP4(REP16(NOP)))
ROWFN(rS, REP16(NOP) " lw $v1, 0x1014($t8)\n nop\n sw $v1, 0x1014($t8)\n" REP16(NOP))
ROWFN(rS0, REP16(NOP) " lw $v1, 0x1014($t8)\n nop\n nop\n" REP16(NOP))
ROWFN(rR, " lb $v1, 0x1803($t8)\n nop\n nop\n nop\n nop\n nop\n nop\n lbu $v1, 0x1803($t8)\n nop\n nop\n lb $v1, 0x1803($t8)\n nop\n nop\n nop\n nop\n" REP16(NOP))

typedef void (*RowFn)(uint32_t, Row *);
static const RowFn FILLS[5] = { rF0, rF16, rF32, rF64, rF128 };
static const char *FN[5] = { "F0", "F16", "F32", "F64", "F128" };
static const uint32_t CHCRS[5] = { 0x11000100u, 0x11400100u, 0x11220100u, 0x11040100u, 0x11000000u };
#define NB 13   /* 5 cold fills, 5 warm fills, S, S0, R */
static Row rows[5][NB];
static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {   /* a fresh sector every 16 rows (32 words each) */
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}

int main() {
    printf("\ncdrom/cd-dma3bcr2\n");
    printf("A 32-word DMA3 out of the CD FIFO; BCR and MADR read after cold / warm straight code, a SPU_DELAY store or CD register reads.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x SPU_DELAY %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020), read32(0x1F801014));
    for (int c = 0; c < 5; c++) {
        for (int f = 0; f < 5; f++) {
            if (!need()) goto out;
            bc_flush(); FILLS[f](CHCRS[c], &rows[c][f]);          /* cold */
            if (!need()) goto out;
            FILLS[f](CHCRS[c], &rows[c][5 + f]);                  /* warm: straight after */
        }
        if (!need()) goto out; rS(CHCRS[c], &rows[c][10]); if (!need()) goto out; rS(CHCRS[c], &rows[c][10]);    /* the second, warm */
        if (!need()) goto out; rS0(CHCRS[c], &rows[c][11]); if (!need()) goto out; rS0(CHCRS[c], &rows[c][11]);
        if (!need()) goto out; rR(CHCRS[c], &rows[c][12]); if (!need()) goto out; rR(CHCRS[c], &rows[c][12]);
    }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int c = 0; c < 5; c++) {
        printf("%08x", CHCRS[c]);
        for (int b = 0; b < NB; b++) {
            const Row &r = rows[c][b];
            const char *nm = b < 5 ? FN[b] : b < 10 ? FN[b - 5] : b == 10 ? "S" : b == 11 ? "S0" : "R";
            printf(" %s%s:%u/%u/%u/%u", b < 5 ? "C" : b < 10 ? "W" : "", nm, r.left, r.moved, r.t, r.end);
        }
        printf("\n");
    }
    printf("\nDone.\n");
    for (;;) {}
}
