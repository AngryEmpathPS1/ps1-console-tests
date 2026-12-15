/*
 * cdrom/cd-dma3bios - a BIOS ROM read under rewritten memory-control delays beside a chopped DMA3 out of the CD, cold or warm (2026-12-15, the
 * CD session; the owner is AngryEmpath).
 *
 * WHY. A fuzz case on the SCPH-7001 (r4 900015-302, op 12): beside a 44-word DMA3 in 2-word pieces with 2-cycle CPU windows, from cold code,
 * BIOS_DELAY rewritten to an 8-bit bus with long delays (low half 03E6h) and COM_DELAY to F461h, one BIOS halfword read, both restored. Nop
 * variants on the console: the rewrite and the read together cost the case +786 cycles cold over the rewrite alone (+175 warm); an emulator
 * that charges the read its own access time reads +21. Is it the read's own time under those delays, or the read meeting the DMA's pieces?
 *
 * WHAT IT DOES. The fuzz host's load (hwtests/fuzz-all main.cpp cdLoad), so a sector waits in the data FIFO, the drive paused. Then rows:
 * MADR, BCR 22, Timer 2 read, CHCR stored, K loop turns (cached), ONE routine (cold: the cache flushed first; warm: run once before),
 * BCR and MADR read, Timer 2 read; CHCR polled until Busy clears (bounded), the time read again.
 *   CHCR 0 (no transfer), 11000100h (1 / 1), 11110100h (2 / 2, the fuzz case's), 11430100h (8 / 16); K 0, 40; cold and warm
 *   routines: N none; D0 the delays stored back unchanged and a BIOS lh; D1 BIOS_DELAY 8-bit / long (03E6h) and a BIOS lh; D1C as D1 with
 *   COM_DELAY F461h; D2C BIOS_DELAY 16-bit / long (13E6h), COM F461h, a BIOS lh; D1Cn as D1C without the read. Delays restored each time.
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "<chcr> K<k> <cold|warm>: N D0 D1 D1C D2C D1Cn" each left/moved/t/end - BCR's words still to go, MADR's words moved,
 * cycles from before the CHCR store to after the second Timer 2 read, to Busy seen clear. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3bios --disc --ntsc --settle=600 --frames=9000 --quiet=6000`.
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

/* the routines, each aligned to a line: t8 = 1F80h << 16, t9 = BFC00000h, t2 / t4 the BIOS_DELAY / COM_DELAY values to use (from the row) */
#define SAVE "lw $t5, 0x1010($t8)\n lw $t6, 0x1020($t8)\n sw $t2, 0x1010($t8)\n sw $t4, 0x1020($t8)\n"
#define READ "lh $t1, 0x779c($t9)\n nop\n"
#define REST "sw $t5, 0x1010($t8)\n sw $t6, 0x1020($t8)\n"
extern "C" void rn(void); extern "C" void rd(void); extern "C" void rx(void);
__asm__(".set push\n.set noreorder\n"
        ".balign 16\n.global rn\nrn:\n jr $ra\n nop\n"
        ".balign 16\n.global rd\nrd:\n " SAVE READ REST " jr $ra\n nop\n"
        ".balign 16\n.global rx\nrx:\n " SAVE REST " jr $ra\n nop\n.set pop\n");

static uint32_t buf[64];
struct Row { uint8_t left, moved; uint16_t t, end; };
#define T2 0x1F801120u

static __attribute__((noinline, aligned(16))) void row(uint32_t ch, uint32_t K, uint32_t fn, uint32_t bd, uint32_t cd, Row *r) {
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF;
    write32(0x1F8010B0, dst); write32(0x1F8010B4, 22);
    uint32_t s, e, bcr, madr, k = K;
    __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n lui $t9, 0xBFC0\n move $t2, %7\n move $t4, %8\n lhu %0, 0x1120($t8)\n sw %5, 0x10B8($t8)\n"
                     " beqz %4, 2f\n nop\n1: bnez %4, 1b\n addiu %4, %4, -1\n2:\n"
                     " jalr %6\n nop\n"
                     " lw %2, 0x10B4($t8)\n lw %3, 0x10B0($t8)\n lhu %1, 0x1120($t8)\n nop\n .set reorder\n"
                     : "=&r"(s), "=&r"(e), "=&r"(bcr), "=&r"(madr), "+r"(k) : "r"(ch), "r"(fn), "r"(bd), "r"(cd)
                     : "t1", "t2", "t4", "t5", "t6", "t8", "t9", "ra", "memory");
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { }
    const uint16_t f = *(volatile uint16_t *)T2;
    r->left = (uint8_t)(bcr & 0xFF); r->moved = (uint8_t)(((madr & 0xFFFFFF) - dst) >> 2);
    r->t = (uint16_t)(e - s); r->end = (uint16_t)(f - s);
}

static const uint32_t CHCRS[4] = { 0, 0x11000100u, 0x11110100u, 0x11430100u };
static const uint32_t KS[2] = { 0, 40 };
static const char *NAMES[6] = { "N", "D0", "D1", "D1C", "D2C", "D1Cn" };
static Row rows[4][2][2][6];
static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}

int main() {
    printf("\ncdrom/cd-dma3bios\n");
    printf("A 22-word chopped DMA3 out of the CD FIFO; K warm loop turns, then ONE routine (cold or warm): BIOS_DELAY / COM_DELAY rewritten, a BIOS lh.\n");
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
    const uint32_t bd0 = read32(0x1F801010), cd0 = read32(0x1F801020);
    printf("Init INT%u/INT%u, Setmode INT%u, BIOS_DELAY %08x COM_DELAY %08x CD_DELAY %08x DPCR %08x\n", i3, i2, sm, bd0, cd0, read32(0x1F801018), read32(0x1F8010F0));
    const uint32_t FN[6] = { (uint32_t)rn, (uint32_t)rd, (uint32_t)rd, (uint32_t)rd, (uint32_t)rd, (uint32_t)rx };
    const uint32_t BD[6] = { bd0, bd0, (bd0 & 0xFFFF0000u) | 0x03E6u, (bd0 & 0xFFFF0000u) | 0x03E6u, (bd0 & 0xFFFF0000u) | 0x13E6u, (bd0 & 0xFFFF0000u) | 0x03E6u };
    const uint32_t CM[6] = { cd0, cd0, cd0, (cd0 & 0xFFFF0000u) | 0xF461u, (cd0 & 0xFFFF0000u) | 0xF461u, (cd0 & 0xFFFF0000u) | 0xF461u };
    Row scratch;
    for (int c = 0; c < 4; c++)
        for (int k = 0; k < 2; k++)
            for (int w = 0; w < 2; w++)
                for (int f = 0; f < 6; f++) {
                    if (c && !need()) goto out;
                    bc_flush();
                    row(0, KS[k], w ? FN[f] : (uint32_t)rn, bd0, cd0, &scratch);   /* no transfer: the row's code (and, warm, the routine) into the cache */
                    row(CHCRS[c], KS[k], FN[f], BD[f], CM[f], &rows[c][k][w][f]);
                }
out:
    write32(0x1F801010, bd0); write32(0x1F801020, cd0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int c = 0; c < 4; c++)
        for (int k = 0; k < 2; k++)
            for (int w = 0; w < 2; w++) {
                printf("%08x K%u %s:", CHCRS[c], KS[k], w ? "warm" : "cold");
                for (int f = 0; f < 6; f++) { const Row &r = rows[c][k][w][f]; printf(" %s:%u/%u/%u/%u", NAMES[f], r.left, r.moved, r.t, r.end); }
                printf("\n");
            }
    printf("\nDone.\n");
    for (;;) {}
}
