/*
 * dma/dma-tie24 - DMA2 (TO THE GPU) AND DMA4 (TO THE SPU) WANTING THE BUS AT ONCE: WHO GOES FIRST, AND WHERE EACH ONE'S BLOCKS FALL (2026-12-24, the spu-fuzz session, for the bus rules'
 * round; main and clock-map's ask)
 *
 * WHY. No recording shows it: hwtests/concurrent-dma starts both back to back, 128 blocks each, and times them to 8 cycles - only the sum. Here one to four blocks of 16 words a channel, the second
 * channel's CHCR store 0-12 nops behind the first's, and each channel's end found on its own.
 *
 * HOW. A CPU read is held while a block has the bus (hwtests/dma-through), so a poll would wait behind both and show neither (this test's first form did). NOTHING OF THE CPU'S IS ON THE BUS here: the
 * channel asked about raises its interrupt (DICR), the CPU's interrupts stay off, and cached code reads COP0 Cause ONCE a trial, K cycles behind the second store (a 2-cycle loop and a nop). The least K
 * that finds IP2 set is that channel's end (plus the interrupt's own way to the CPU, the same in every row: the A rows). DICR bit 0-6 asks the interrupt at each block: then it is the FIRST block's end.
 * Every trial starts at one place against the DRAM refresh (rfr-anchor4's probe and align): al 0 the refresh just gone, al 1 128 cycles later, so that one falls due ~100 cycles in. All code of the trial
 * is one block under 4 KB, and each trial is that code twice with nothing between: a dry run that stores 0 to both CHCRs, then the one that counts, so it is cached whatever ran before.
 *
 * ROWS. G first prio load n2 n4 al : 13 entries, the nops between the stores 0-12, each  E2 E4 [f2] [f4] o b
 *   first 2 or 4: the channel whose CHCR is stored first; prio 2 (DPCR: DMA2 above DMA4), 4 (DMA4 above), = (both 3, as Sony's libraries set them)
 *   load 0 none, 1 one uncached RAM load straight behind the second store (the CPU then stands until the bus gives it: an end before that reads K 0)
 *   n2 n4 the blocks: 1 1, 2 1, 4 1, 1 2.   E2 / E4 each channel's end, f2 / f4 its first block's end if it has more than one (K; -1: not in 2,047)
 *   o: where K = 0 fell, as b counts time (the read behind K = 2,047 less 2,047): the CPU can be held at the second store, and E + o is an end's own time
 *   b: a Timer 2 read 3 cycles behind the second store (behind the load, if any): its value less the align's target - when the bus was first the CPU's
 * A 2 / A 4 rows: each channel alone (the other's store writes 0), n 1 2 4 / 1 2. No assertions; an open recording, not to be fitted in src before the round has answered (main).
 * PREDICTED (committed before a console ran it): hwtests/dma-tie24/FORECAST.md. THE RULE: run here first: `node hwtests/run.js dma-tie24`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define I_STAT 0x1F801070u
#define I_MASK 0x1F801074u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define MADR(c) (0x1F801080u + (c) * 16u)
#define BCR(c)  (0x1F801084u + (c) * 16u)
#define CHCR(c) (0x1F801088u + (c) * 16u)

struct Tie { uint32_t a, va, b, vb, reg, t2, block, tail, q, last, ram, target, value, when; };
extern "C" { uint32_t rf_probe(volatile uint16_t *t2, uint32_t target, volatile uint32_t *ram); void tie_pair(Tie *dry, Tie *t); extern uint32_t tie_blocks[], tie_tail0[], tie_tail1[], tie_last[]; }
/* rfr-anchor4's align and probe, then the trial. One contiguous block, so nothing in it evicts another part of it. */
__asm__(
    ".text\n.set push\n.set noreorder\n.set noat\n.balign 4096\n"
    "tie_align:\n  lui $t7, 2\n"
    "1:\n  lhu $t0, 0($a0)\n  addiu $t7, $t7, -1\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  beqz $t7, 3f\n  sltiu $t2, $t1, 240\n  beqz $t2, 1b\n  nop\n"
    "  lhu $t0, 0($a0)\n  nop\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  addiu $t1, $t1, -16\n  bltz $t1, 3f\n  nop\n  sltiu $t2, $t1, 256\n  beqz $t2, 3f\n  nop\n"
    "  la $t3, 2f\n  sll $t1, $t1, 2\n  subu $t3, $t3, $t1\n  jr $t3\n  nop\n  .rept 256\n  nop\n  .endr\n"
    "2:\n3:\n  jr $ra\n  nop\n"
    ".global rf_probe\nrf_probe:\n  move $t9, $ra\n  jal tie_align\n  nop\n  lhu $t4, 0($a0)\n  lw $t5, 0($a2)\n  lhu $t6, 0($a0)\n  nop\n  subu $v0, $t6, $t4\n  andi $v0, $v0, 0xFFFF\n  jr $t9\n  nop\n"
    ".global tie_pair\ntie_pair:\n  addiu $sp, $sp, -16\n  sw $ra, 0($sp)\n  sw $a1, 4($sp)\n  jal tie_run\n  nop\n  lw $a0, 4($sp)\n  jal tie_run\n  nop\n  lw $ra, 0($sp)\n  nop\n  jr $ra\n  addiu $sp, $sp, 16\n"   /* a dry run (both stores 0), then the trial, nothing between */
    ".global tie_run\ntie_run:\n  addiu $sp, $sp, -48\n  sw $ra, 0($sp)\n  sw $s0, 4($sp)\n  sw $s1, 8($sp)\n  sw $s2, 12($sp)\n  sw $s3, 16($sp)\n  sw $s4, 20($sp)\n  sw $s5, 24($sp)\n  sw $s6, 28($sp)\n  sw $s7, 32($sp)\n"
    "  move $a3, $a0\n  lw $s0, 0($a3)\n  lw $s1, 4($a3)\n  lw $s2, 8($a3)\n  lw $s3, 12($a3)\n  lw $s4, 16($a3)\n  lw $s5, 20($a3)\n  lw $s6, 24($a3)\n  lw $s7, 28($a3)\n  lw $t8, 32($a3)\n  lw $t9, 36($a3)\n  lw $t6, 40($a3)\n"
    "  lw $a1, 44($a3)\n  jal tie_align\n  move $a0, $s5\n  jr $s6\n  nop\n"
    ".balign 64\n.global tie_blocks\ntie_blocks:\n"
    ".irp d,0,1,2,3,4,5,6,7,8,9,10,11,12\n  .balign 64\n  sw $s1, 0($s0)\n  .rept \\d\n  nop\n  .endr\n  sw $s3, 0($s2)\n  jr $s7\n  nop\n.endr\n"
    ".balign 16\n.global tie_tail1\ntie_tail1:\n  lw $t4, 0($t6)\n  nop\n  nop\n  nop\n"
    ".global tie_tail0\ntie_tail0:\n1:\n  bnez $t8, 1b\n  addiu $t8, $t8, -1\n  jr $t9\n  nop\n"
    ".global tie_last\ntie_last:\n  nop\n  mfc0 $v0, $13\n  lhu $v1, 0($s5)\n  nop\n  sw $v0, 48($a3)\n  sw $v1, 52($a3)\n"
    "  lw $ra, 0($sp)\n  lw $s0, 4($sp)\n  lw $s1, 8($sp)\n  lw $s2, 12($sp)\n  lw $s3, 16($sp)\n  lw $s4, 20($sp)\n  lw $s5, 24($sp)\n  lw $s6, 28($sp)\n  lw $s7, 32($sp)\n  jr $ra\n  addiu $sp, $sp, 48\n"
    ".set pop\n");

static volatile uint16_t *const T2C = (volatile uint16_t *)T2_COUNT;
static uint32_t src[64] __attribute__((aligned(64)));
static uint32_t ramWord __attribute__((aligned(16)));
static uint8_t tab[256];
static uint32_t R;   /* the Timer 2 low byte at which a RAM load meets the refresh */

static void wait(uint32_t c) { uint16_t t0 = read16(T2_COUNT); uint32_t n = 0; while (n < c) { const uint16_t t = read16(T2_COUNT); n += (uint16_t)(t - t0); t0 = t; } }
static uint32_t probe() {
    for (int pass = 0; pass < 2; pass++) for (uint32_t p = 0; p < 256; p++) {
        const uint32_t d = rf_probe(T2C, ((((uint32_t)*T2C + 600u) & 0xFF00u) | p) & 0xFFFF, (volatile uint32_t *)((uint32_t)&ramWord | 0x20000000u));
        if (pass) tab[p] = d > 255 ? 255 : (uint8_t)d;
    }
    uint32_t b = 0; for (uint32_t p = 1; p < 256; p++) if (tab[p] > tab[b]) b = p;
    for (int i = 0; i < 255 && tab[(b + 255) & 255] == tab[b]; i++) b = (b + 255) & 255;
    return b;
}

static uint16_t cnt = 0xC000;
static void spuMode(int m) { cnt = (uint16_t)((cnt & ~0x30) | (m << 4)); write16(SPU(0x1AA), cnt); for (int i = 0; i < 100000 && (read16(SPU(0x1AE)) & 0x3F) != (cnt & 0x3F); i++) {} }

struct Shape { int first, prio, load, n2, n4, al; };   /* n 0: that channel's store writes 0 (alone rows) */
static int32_t when, zero;
static uint32_t one(const Shape &s, int d, int ch, bool each, uint32_t K) {   /* true: ch's interrupt was at the CPU K behind the second store */
    static Tie t, dry;
    write32(CHCR(2), 0); write32(CHCR(4), 0);
    const uint32_t p2 = s.prio == 2 ? 2 : s.prio == 4 ? 5 : 3, p4 = s.prio == 2 ? 5 : s.prio == 4 ? 2 : 3;   /* 0 is the highest */
    write32(DPCR, (0x07654321u & ~0x000F0F00u) | ((8u | p2) << 8) | ((8u | p4) << 16));
    write32(GP1, 0x01000000u); write32(GP1, 0x04000002u);
    if (s.n2) { write32(GP0, 0xA0000000u); write32(GP0, 0x01000280u); write32(GP0, ((uint32_t)s.n2 << 16) | 32u); }   /* 32 x n halfwords at 640,256 */
    spuMode(0); write16(SPU(0x1A6), 0x5000 / 8); spuMode(2);
    write32(MADR(2), (uint32_t)src & 0xFFFFFF); write32(BCR(2), ((uint32_t)(s.n2 ? s.n2 : 1) << 16) | 16u);
    write32(MADR(4), (uint32_t)src & 0xFFFFFF); write32(BCR(4), ((uint32_t)(s.n4 ? s.n4 : 1) << 16) | 16u);
    wait(3000);
    write32(DICR, 0x7F000000u | (1u << 23) | (1u << (16 + ch)) | (each ? 1u << ch : 0u)); write32(I_STAT, ~8u);
    const int f = s.first, g = f == 2 ? 4 : 2, nf = f == 2 ? s.n2 : s.n4, ng = g == 2 ? s.n2 : s.n4;
    t.a = CHCR(f); t.va = nf ? 0x01000201u : 0; t.b = CHCR(g); t.vb = ng ? 0x01000201u : 0;
    t.reg = 0; t.t2 = T2_COUNT; t.block = (uint32_t)tie_blocks + (uint32_t)d * 64u; t.tail = (uint32_t)(s.load ? tie_tail1 : tie_tail0);
    t.q = K >> 1; t.last = (uint32_t)tie_last + ((K & 1) ? 0 : 4); t.ram = (uint32_t)&ramWord | 0x20000000u;
    t.target = ((((uint32_t)read16(T2_COUNT) + 700u) & 0xFF00u) + R + 24u + (s.al ? 128u : 0u)) & 0xFFFFu;
    dry = t; dry.va = 0; dry.vb = 0; dry.q = 1;
    t.target = (t.target + 1024u) & 0xFFFFu;   /* the same place against the refresh, 4 periods on */
    tie_pair(&dry, &t);
    when = (int32_t)((t.when - t.target) & 0xFFFFu);
    for (int i = 0; i < 20000 && ((read32(CHCR(2)) | read32(CHCR(4))) & 0x01000000u); i++) {}
    wait(1200);
    return t.value;
}
/* the least K (0-2047) that finds ch's interrupt */
static int search(const Shape &s, int d, int ch, bool each) {
    const uint32_t v = one(s, d, ch, each, 2047); zero = when - 2047;   /* the bus long free: the read came straight behind its K */
    if (!(v & 0x400u)) return -1;
    int lo = -1, hi = 2047;
    while (hi - lo > 1) { const int m = (lo + hi) >> 1; if (one(s, d, ch, each, (uint32_t)m) & 0x400u) hi = m; else lo = m; }
    return hi;
}
static void row(const Shape &s) {
    for (int d = 0; d <= 12; d++) {
        if (s.n2) printf(" %d", search(s, d, 2, false));
        if (s.n4) printf(" %d", search(s, d, 4, false));
        if (s.n2 > 1) printf(" f%d", search(s, d, 2, true));
        if (s.n4 > 1) printf(" f%d", search(s, d, 4, true));
        const int32_t o = zero; one(s, d, s.n2 ? 2 : 4, false, 0); printf(" o%d b%d", (int)o, (int)when);
        printf(d < 12 ? "," : "\n");
    }
}

int main() {
    printf("\ndma/dma-tie24\n");
    printf("DMA2 to the GPU and DMA4 to the SPU, one to four blocks of 16 words, the second CHCR store 0-12 nops behind the first: G first prio load n2 n4 al : E2 E4 [f2] [f4] o b. No assertions.\n");
    EnterCriticalSection();
    const uint32_t im = read32(I_MASK); write32(I_MASK, 8u);   /* DMA alone reaches Cause */
    write16(T2_MODE, 0);
    write32(0x1F801014, 0x220931E1);
    write16(SPU(0x1AA), 0xC000); write16(SPU(0x1AC), 0x0004);
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    for (int i = 0; i < 64; i++) src[i] = 0;
    R = probe(); printf("R %u\n", (unsigned)R);
    { const Shape w = { 2, 3, 1, 1, 1, 0 }; for (int d = 0; d <= 12; d++) { one(w, d, 2, false, 9); one(w, d, 4, false, 8); } }   /* everything cached */
    static const int N2[4] = { 1, 2, 4, 1 }, N4[4] = { 1, 1, 1, 2 }, PR[3] = { 2, 4, 3 };
    for (int al = 0; al < 2; al++) {
        for (int n = 1; n <= 4; n *= 2) { const Shape s = { 2, 3, 0, n, 0, al }; printf("A 2 %d %d :", n, al); row(s); }
        for (int n = 1; n <= 2; n++) { const Shape s = { 4, 3, 0, 0, n, al }; printf("A 4 %d %d :", n, al); row(s); }
    }
    for (int f = 2; f <= 4; f += 2) for (int p = 0; p < 3; p++) for (int l = 0; l < 2; l++) for (int n = 0; n < 4; n++) for (int al = 0; al < 2; al++) {
        const Shape s = { f, PR[p], l, N2[n], N4[n], al };
        printf("G %d %c %d %d %d %d :", f, PR[p] == 3 ? '=' : '0' + PR[p], l, N2[n], N4[n], al); row(s);
    }
    printf("R %u\n", (unsigned)probe());
    write32(DPCR, 0x07654321u); write32(DICR, 0x7F000000u); write32(I_STAT, ~8u); write32(I_MASK, im);
    printf("\ndma/dma-tie24: Done.\n");
    return 0;
}
