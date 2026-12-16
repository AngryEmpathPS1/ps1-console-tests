/*
 * cdrom/cd-dma3com - what a DMA3 out of the CD costs a word under rewritten CD_DELAY / COM_DELAY, when a mid-transfer rewrite takes hold,
 * and whether a line fill right behind a slow read goes before the transfer (2026-12-15, the CD session; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3bios showed a DMA3 word costing COM3 (bit 11) and a COM_DELAY rewrite taking hold mid-transfer; three things it
 * did not ask: (A) the word's cost at each CD_DELAY read delay, bit 11 on and off - a fuzz case (r4 900016-307) lowers the read delay to 0
 * mid-transfer and the console's time did not move; (B) how many pieces a COM_DELAY F461h store and its restore slow, by the instructions
 * between them, and with an on-die or a BIOS read between; (C) a fuzz case (r3 900011-308) starts an unchopped DMA3 and reads the SPU the
 * very next instruction: the console finished at once, so the next line's fill did not wait for the transfer.
 *
 * WHAT IT DOES. The fuzz host's load (Setloc, ReadN, INT1, Want Data, Pause, INT2) so a sector waits in the FIFO, then rows of a 22-word DMA3:
 *   A pre <chcr> <v>: CD_DELAY's low half set to v before the CHCR store, restored after Busy clears. mid: set by the first instruction
 *     after the CHCR store instead. v: read delay 0, 1, 2, 4, 8 with bit 11 (COM3), 0 and 4 without; CHCRs unchopped, 2 / 2, 4 / 128.
 *   B <chcr> <form>: COM_DELAY F461h stored and restored by a cached routine right after the CHCR store, g nops between (0-48), or a
 *     Timer 0 read (T) or a BIOS read (R) between; CHCRs 1 / 1, 2 / 2, 4 / 4.
 *   C <read> <cold|warm>: an unchopped DMA3's CHCR store, the next instruction a read of one region (none, SPU, CD, BIOS, Timer 0, RAM),
 *     a nop, then the next cache line's Timer 2 read. Cold: the cache flushed first.
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. A / B: "... end <e> left <l>" - cycles from before the CHCR store to Busy seen clear, BCR's words left when the
 * routine returned. C: "t <t> end <e>" - t from before the CHCR store to the next line's timer read. No assertions - compare against your
 * emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3com --disc --ntsc --frames=20000 --quiet=3000` (or `node tools/hwrunner.js cd-dma3com --emu --disc`).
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

/* routines, each on its own cache line: t8 = 1F80h << 16, t9 = BFC00000h, t2 the CD_DELAY value, t4 / t6 COM_DELAY's new / old value */
#define BG(n) ".balign 16\n.global bg" #n "\nbg" #n ":\n sw $t4, 0x1020($t8)\n .rept " #n "\n nop\n .endr\n sw $t6, 0x1020($t8)\n jr $ra\n nop\n"
extern "C" void rn(void); extern "C" void am(void); extern "C" void bT(void); extern "C" void bR(void);
extern "C" void bg0(void); extern "C" void bg1(void); extern "C" void bg2(void); extern "C" void bg4(void); extern "C" void bg8(void);
extern "C" void bg16(void); extern "C" void bg32(void); extern "C" void bg48(void);
__asm__(".set push\n.set noreorder\n"
        ".balign 16\n.global rn\nrn:\n jr $ra\n nop\n"
        ".balign 16\n.global am\nam:\n sw $t2, 0x1018($t8)\n jr $ra\n nop\n"
        ".balign 16\n.global bT\nbT:\n sw $t4, 0x1020($t8)\n lhu $t1, 0x1100($t8)\n nop\n sw $t6, 0x1020($t8)\n jr $ra\n nop\n"
        ".balign 16\n.global bR\nbR:\n sw $t4, 0x1020($t8)\n lhu $t1, 0x0100($t9)\n nop\n sw $t6, 0x1020($t8)\n jr $ra\n nop\n"
        BG(0) BG(1) BG(2) BG(4) BG(8) BG(16) BG(32) BG(48)
        ".set pop\n");
/* C's routines: line 0 = the start time, the CHCR store, the read (or a nop), a nop; line 1 = the Timer 2 read. a0 = CHCR, t7 = address */
extern "C" uint32_t cN(uint32_t, uint32_t); extern "C" uint32_t cH(uint32_t, uint32_t); extern "C" uint32_t cB(uint32_t, uint32_t);
#define CR(name, RD) ".balign 16\n.global " #name "\n" #name ":\n lui $t8, 0x1F80\n move $t7, $a1\n nop\n nop\n" \
    " lhu $t0, 0x1120($t8)\n sw $a0, 0x10B8($t8)\n " RD "\n nop\n" \
    " lhu $t3, 0x1120($t8)\n nop\n subu $v0, $t3, $t0\n jr $ra\n andi $v0, $v0, 0xFFFF\n"
__asm__(".set push\n.set noreorder\n" CR(cN, "nop") CR(cH, "lhu $t1, 0($t7)") CR(cB, "lbu $t1, 0($t7)") ".set pop\n");

static uint32_t buf[64], ram[4];
struct Row { uint8_t left; uint16_t end; };
#define T2 0x1F801120u

static __attribute__((noinline, aligned(16))) void row(uint32_t ch, uint32_t fn, uint32_t cdv, uint32_t comn, uint32_t como, Row *r) {
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF;
    write32(0x1F8010B0, dst); write32(0x1F8010B4, 22);
    uint32_t s, bcr;
    __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n lui $t9, 0xBFC0\n move $t2, %4\n move $t4, %5\n move $t6, %6\n lhu %0, 0x1120($t8)\n sw %2, 0x10B8($t8)\n"
                     " jalr %3\n nop\n"
                     " lw %1, 0x10B4($t8)\n nop\n .set reorder\n"
                     : "=&r"(s), "=&r"(bcr) : "r"(ch), "r"(fn), "r"(cdv), "r"(comn), "r"(como)
                     : "t1", "t2", "t4", "t6", "t8", "t9", "ra", "memory");
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { }
    const uint16_t f = *(volatile uint16_t *)T2;
    r->left = (uint8_t)(bcr & 0xFF); r->end = (uint16_t)(f - s);
}

static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}

static const uint32_t ACH[3] = { 0x11000000u, 0x11110100u, 0x11720100u };
static const uint16_t AV[7] = { 0x0803, 0x0813, 0x0823, 0x0843, 0x0883, 0x0003, 0x0043 };
static const uint32_t BCH[3] = { 0x11000100u, 0x11110100u, 0x11220100u };
static const char *BN[10] = { "g0", "g1", "g2", "g4", "g8", "g16", "g32", "g48", "T", "R" };

int main() {
    printf("\ncdrom/cd-dma3com\n");
    printf("A 22-word DMA3 out of the CD FIFO under CD_DELAY / COM_DELAY rewrites (A, B), and a read right behind its CHCR store (C).\n");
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
    const uint32_t cd0 = read32(0x1F801018), com0 = read32(0x1F801020);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x BIOS_DELAY %08x DPCR %08x\n", i3, i2, sm, cd0, com0, read32(0x1F801010), read32(0x1F8010F0));
    const uint32_t comF = (com0 & 0xFFFF0000u) | 0xF461u;
    const uint32_t BF[10] = { (uint32_t)bg0, (uint32_t)bg1, (uint32_t)bg2, (uint32_t)bg4, (uint32_t)bg8, (uint32_t)bg16, (uint32_t)bg32, (uint32_t)bg48, (uint32_t)bT, (uint32_t)bR };
    static Row ra[2][3][7], rb[3][10];
    static uint16_t ct[6][2], ce[6][2];
    Row sc;
    /* A */
    for (int m = 0; m < 2; m++)
        for (int c = 0; c < 3; c++)
            for (int v = 0; v < 7; v++) {
                if (!need()) goto out;
                const uint32_t cdv = (cd0 & 0xFFFF0000u) | AV[v];
                row(0, m ? (uint32_t)am : (uint32_t)rn, cd0, com0, com0, &sc);   /* warm: the row and the routine cached */
                if (!m) write32(0x1F801018, cdv);
                row(ACH[c], m ? (uint32_t)am : (uint32_t)rn, cdv, com0, com0, &ra[m][c][v]);
                write32(0x1F801018, cd0);
            }
    /* B */
    for (int c = 0; c < 3; c++)
        for (int f = 0; f < 10; f++) {
            if (!need()) goto out;
            row(0, BF[f], cd0, com0, com0, &sc);
            row(BCH[c], BF[f], cd0, comF, com0, &rb[c][f]);
            write32(0x1F801020, com0);
        }
    /* C */
    {
        const uint32_t AD[6] = { 0, 0x1F801DAEu, 0x1F801800u, 0xBFC00100u, 0x1F801100u, ((uint32_t)ram & 0x1FFFFFFF) | 0xA0000000u };
        for (int rr = 0; rr < 6; rr++)
            for (int w = 0; w < 2; w++) {
                if (!need()) goto out;
                const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF;
                uint32_t (*fn)(uint32_t, uint32_t) = rr == 0 ? cN : rr == 2 ? cB : cH;
                if (w) fn(0, rr ? AD[rr] : 0xA0000000u | (((uint32_t)ram) & 0x1FFFFFFF)); else bc_flush();
                write32(0x1F8010B0, dst); write32(0x1F8010B4, 22);
                const uint16_t s = *(volatile uint16_t *)T2;
                ct[rr][w] = (uint16_t)fn(0x11000000u, rr ? AD[rr] : 0xA0000000u | (((uint32_t)ram) & 0x1FFFFFFF));
                for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { }
                ce[rr][w] = (uint16_t)(*(volatile uint16_t *)T2 - s);
            }
    }
out:
    write32(0x1F801018, cd0); write32(0x1F801020, com0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int m = 0; m < 2; m++)
        for (int c = 0; c < 3; c++) {
            printf("A %s %08x:", m ? "mid" : "pre", ACH[c]);
            for (int v = 0; v < 7; v++) printf(" %04x:%u/%u", AV[v], ra[m][c][v].end, ra[m][c][v].left);
            printf("\n");
        }
    for (int c = 0; c < 3; c++) {
        printf("B %08x:", BCH[c]);
        for (int f = 0; f < 10; f++) printf(" %s:%u/%u", BN[f], rb[c][f].end, rb[c][f].left);
        printf("\n");
    }
    {
        static const char *CN[6] = { "none", "spu", "cd", "bios", "timer", "ram" };
        for (int rr = 0; rr < 6; rr++) printf("C %s: cold t %u end %u, warm t %u end %u\n", CN[rr], ct[rr][0], ce[rr][0], ct[rr][1], ce[rr][1]);
    }
    printf("\nDone.\n");
    for (;;) {}
}
