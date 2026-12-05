/*
 * dma/dma-otc-read - a read right behind a second OTC's start, with one instruction or none between the two OTCs, warm (2026-12-04, the clock-map
 * session; the SCPH-7001 scoreboard r2's warm DMA shrinks, a8da660c1).
 *
 * WHY. 900006-98's shrink runs `OTC (25); ctc2; OTC (54); lw DMA0 MADR`: warm 52 cycles on the 7001, this core 110; without the read both 46; without the
 * ctc2 (otc; otc; read) 141 on the console and 140 here. So with a ctc2 between the OTCs the console's read waits for nothing. Which instruction
 * does that, which read, and did both OTCs run?
 * WHAT IT DOES. Warm (each trial twice, the second kept; both tables A5A5A5A5h first, apart in RAM), DMA6 enabled, COP2 enabled: OTC 1 in the console
 * fuzzer's store form (MADR A1, BCR n1), X, OTC 2 (MADR A2, BCR n2), then at once the read R, then Timer 2; after it CHCR polled idle (bounded) and
 * both tables read back. X: 0 none, 1 nop, 2 ctc2 s6,r56 (the shrink's word), 3 mtc2 s6,r8, 4 addiu, 5 ctc2 then nop. R: 0 lw DMA0 MADR (the
 * shrink's), 1 lw CHCR6, 2 lhu Timer 2. (n1, n2) = (25, 54) (the shrink's) and (16, 31).
 *   D n1 n2 X R  t  v  w1 w2 top1 top2  idleT
 * t: Timer 2 just after R, less just before OTC 1's first store; v the value R read (R 2: its own count, less the start); idleT from the same
 * start to the first CHCR read that shows it idle. No assertions. THE RULE: run here first: `node hwtests/run.js dma-otc-read`.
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

#define OTCF(MA, NB) " addiu $at, " MA ", 0\n sw $at, 0x10E0($t0)\n addiu $at, " NB ", 0\n sw $at, 0x10E4($t0)\n lui $at, 0x1100\n ori $at, $at, 2\n sw $at, 0x10E8($t0)\n"
#define X0 ""
#define X1 " nop\n"
#define X2 " ctc2 $22, $24\n"
#define X3 " mtc2 $22, $8\n"
#define X4 " addiu $t2, $t2, 1\n"
#define X5 " ctc2 $22, $24\n nop\n"
#define R0 " lw $v1, 0x1080($t0)\n"
#define R1 " lw $v1, 0x10E8($t0)\n"
#define R2 " lhu $v1, 0x1120($t0)\n"
/* a0 A1, a1 n1, a2 A2, a3 n2; returns the start in v0's low half and the end in its high half; the value R read goes to rdv */
extern "C" { volatile uint32_t rdv = 0; }
#define RD(name, X, RR) extern "C" uint32_t name(uint32_t a1, uint32_t n1, uint32_t a2, uint32_t n2); \
  __asm__(".set push\n.set noreorder\n.set noat\n.text\n.balign 16\n.global " #name "\n" #name ":\n" \
    " lui $t0, 0x1F80\n lhu $t3, 0x1120($t0)\n" OTCF("$a0", "$a1") X OTCF("$a2", "$a3") RR \
    " lhu $t4, 0x1120($t0)\n la $t5, rdv\n sw $v1, 0($t5)\n sll $t4, $t4, 16\n or $v0, $t4, $t3\n jr $ra\n nop\n.set pop\n");
#define ROWX(X, n) RD(r##n##0, X, R0) RD(r##n##1, X, R1) RD(r##n##2, X, R2)
ROWX(X0, 0) ROWX(X1, 1) ROWX(X2, 2) ROWX(X3, 3) ROWX(X4, 4) ROWX(X5, 5)
typedef uint32_t (*rd_t)(uint32_t, uint32_t, uint32_t, uint32_t);
static const rd_t F[6][3] = { { r00, r01, r02 }, { r10, r11, r12 }, { r20, r21, r22 }, { r30, r31, r32 }, { r40, r41, r42 }, { r50, r51, r52 } };

static void fill() { for (int i = 0; i < TW; i++) { tab1[i] = PAT; tab2[i] = PAT; } }
static uint32_t idleT;
static void waitIdle(uint16_t t0) { idleT = 0xFFFF; for (int i = 0; i < 4000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(T2_COUNT); if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } } }
static int count(const uint32_t *t) { int n = 0; for (int i = 0; i < TW; i++) if (t[i] != PAT) n++; return n; }

int main() {
    printf("\ndma/dma-otc-read\n");
    printf("A read behind a second OTC's start, X between the OTCs, warm: D n1 n2 X R  t v  w1 w2 top1 top2  idleT. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr = read32(DPCR); write32(DPCR, dpcr | 0x08000000u);
    pad[0] = 0;
    const uint32_t A1 = ((uint32_t)&tab1[TW - 2]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[TW - 2]) & 0xFFFFFF;
    static const uint32_t N[2][2] = { { 25, 54 }, { 16, 31 } };
    for (int ni = 0; ni < 2; ni++) for (int x = 0; x < 6; x++) for (int r = 0; r < 3; r++) {
        uint32_t res = 0;
        for (int rep = 0; rep < 2; rep++) { fill(); res = F[x][r](A1, N[ni][0], A2, N[ni][1]); waitIdle((uint16_t)res); }
        const uint16_t t0 = (uint16_t)res, t1 = (uint16_t)(res >> 16);
        const uint32_t v = r == 2 ? (uint16_t)(rdv - t0) : rdv;
        printf("D %u %u %d %d  %u %08x  %d %d %06x %06x  %u\n", (unsigned)N[ni][0], (unsigned)N[ni][1], x, r, (unsigned)(uint16_t)(t1 - t0), (unsigned)v,
               count(tab1), count(tab2), (unsigned)(tab1[TW - 2] & 0xFFFFFF), (unsigned)(tab2[TW - 2] & 0xFFFFFF), (unsigned)idleT);
    }
    write32(DPCR, dpcr); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read: Done.\n");
    for (;;) VSync(0);
}
