/*
 * dma/dma-otc-read5 - r2 900006-98 case 4's timing read moved away from the second OTC's start (2026-12-04, the clock-map session; main's ask through
 * AngryEmpath: chase why that case's read waits).
 *
 * WHY. `OTC 25; OTC 54; lw DMA0 MADR` reads warm 141 on the SCPH-7001 in the fuzz host but 80 in hwtests/dma-otc-read / -read3 / -read4 on four consoles,
 * whatever the host's DPCR / DICR / DMA registers / display (read3) and at every refresh phase (read4). In the host the Timer 2 read that ends the
 * timing comes after the case's `jr ra` and its delay slot (wrap.s fz_timed), two instructions later than in those tests. v0.377.368 measured that a
 * read behind a DMA6 start waits for it unless it is behind fresh MADR / BCR stores: does the timing read's distance decide?
 * WHAT IT DOES. As dma-otc-read (warm, tables A5A5A5A5h first, COP2 on, DPCR channel 6 on): OTC 1 (25), X (0 none, 1 nop), OTC 2 (54), lw DMA0 MADR,
 * then D nops (D 0, 1, 2, 3, 4, 6, 8) and the Timer 2 read; D 9 is the host's own ending - jr to a stub, its delay slot a nop, the stub's first
 * instruction the Timer 2 read.
 *   R X x D d  t  w1 w2  idleT
 * No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define PAT 0xA5A5A5A5u
#define TW 64
static uint32_t tab1[TW] __attribute__((aligned(16)));
static uint32_t pad[256];
static uint32_t tab2[TW] __attribute__((aligned(16)));

#define STR_(x) #x
#define STR(x) STR_(x)
#define OTCF(MA, NB) " addiu $at, " MA ", 0\n sw $at, 0x10E0($t0)\n addiu $at, " NB ", 0\n sw $at, 0x10E4($t0)\n lui $at, 0x1100\n ori $at, $at, 2\n sw $at, 0x10E8($t0)\n"
#define END " nop\n sll $t4, $t4, 16\n or $v0, $t4, $t3\n jr $ra\n nop\n"
#define RD(name, X, D) extern "C" uint32_t name(uint32_t, uint32_t, uint32_t, uint32_t); \
  __asm__(".set push\n.set noreorder\n.set noat\n.text\n.balign 16\n.global " #name "\n" #name ":\n" \
    " lui $t0, 0x1F80\n lhu $t3, 0x1120($t0)\n" OTCF("$a0", "$a1") X OTCF("$a2", "$a3") " lw $v1, 0x1080($t0)\n" \
    ".rept " STR(D) "\n nop\n.endr\n lhu $t4, 0x1120($t0)\n" END ".set pop\n");
/* D 9: the host's ending - jr to a stub (another line), a nop in the slot, the Timer 2 read first there */
#define RJ(name, X) extern "C" uint32_t name(uint32_t, uint32_t, uint32_t, uint32_t); \
  __asm__(".set push\n.set noreorder\n.set noat\n.text\n.balign 16\n.global " #name "\n" #name ":\n" \
    " lui $t0, 0x1F80\n lhu $t3, 0x1120($t0)\n la $t6, " #name "_s\n" OTCF("$a0", "$a1") X OTCF("$a2", "$a3") " lw $v1, 0x1080($t0)\n" \
    " jr $t6\n nop\n.balign 16\n" #name "_s:\n lhu $t4, 0x1120($t0)\n" END ".set pop\n");
#define ROWS(x, X) RD(r##x##_0, X, 0) RD(r##x##_1, X, 1) RD(r##x##_2, X, 2) RD(r##x##_3, X, 3) RD(r##x##_4, X, 4) RD(r##x##_6, X, 6) RD(r##x##_8, X, 8) RJ(r##x##_j, X)
ROWS(0, "") ROWS(1, " nop\n")
typedef uint32_t (*rd_t)(uint32_t, uint32_t, uint32_t, uint32_t);
static const rd_t F[2][8] = { { r0_0, r0_1, r0_2, r0_3, r0_4, r0_6, r0_8, r0_j }, { r1_0, r1_1, r1_2, r1_3, r1_4, r1_6, r1_8, r1_j } };
static const int DS[8] = { 0, 1, 2, 3, 4, 6, 8, 9 };
static void fill() { for (int i = 0; i < TW; i++) { tab1[i] = PAT; tab2[i] = PAT; } }
static uint32_t idleT;
static void waitIdle(uint16_t t0) { idleT = 0xFFFF; for (int i = 0; i < 4000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(T2_COUNT); if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } } }
static int count(const uint32_t *t) { int n = 0; for (int i = 0; i < TW; i++) if (t[i] != PAT) n++; return n; }

int main() {
    printf("\ndma/dma-otc-read5\n");
    printf("r2 900006-98 case 4 with its timing read D nops on (9: the host's jr ending): R X x D d  t  w1 w2  idleT. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR); write32(DPCR, dpcr0 | 0x08000000u);
    pad[0] = 0;
    const uint32_t A1 = ((uint32_t)&tab1[TW - 2]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[TW - 2]) & 0xFFFFFF;
    for (int x = 0; x < 2; x++) for (int d = 0; d < 8; d++) {
        uint32_t res = 0;
        for (int rep = 0; rep < 2; rep++) { fill(); res = F[x][d](A1, 25, A2, 54); waitIdle((uint16_t)res); }
        printf("R X %d D %d  %u  %d %d  %u\n", x, DS[d], (unsigned)(uint16_t)((res >> 16) - (uint16_t)res), count(tab1), count(tab2), (unsigned)idleT);
    }
    write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read5: Done.\n");
    for (;;) VSync(0);
}
