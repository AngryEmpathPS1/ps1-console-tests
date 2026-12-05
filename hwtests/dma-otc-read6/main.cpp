/*
 * dma/dma-otc-read6 - which of the second OTC's stores the first takes, in the console fuzzer's store form, by what is between them (2026-12-04, the
 * clock-map session; main's ask through AngryEmpath: chase r2 900006-98 case 4).
 *
 * WHY. hwtests/dma-otc-read5 (four consoles alike): `OTC 25; OTC 54; lw DMA0 MADR` then a Timer 2 read one or more instructions on reads 141 - the read
 * waits for OTC 2, as in the fuzz host - but with one nop between the OTCs 52 at every distance; CHCR6 idle 173 against 126. This core takes OTC 2's MADR
 * into OTC 1 in both and runs OTC 2 after. A single 54-word OTC in the nop rows (OTC 1 taking both stores, OTC 2's start absorbed) would read that way;
 * the tables of read5 cannot tell (OTC 2 writes over OTC 1's table there). With OTC 2's BCR stored FIRST they can (dma-otc-pair's v1): OTC 1 taking the
 * first store alone writes OTC 2's 54 words into its own table.
 * WHAT IT DOES. Warm (twice, the second kept; tables A5A5A5A5h first, apart), COP2 on, DPCR channel 6 on: OTC 1 (MADR A1, BCR 25) in the fuzzer's form,
 * X (0 none, 1 nop, 2 two nops), OTC 2 with its stores in order V (0: MADR A2 then BCR 54, as the fuzzer; 1: BCR 54 then MADR A2), each built by an
 * ALU instruction as the fuzzer's, its CHCR; lw DMA0 MADR; a nop; Timer 2. CHCR polled idle after.
 *   S V v X x  t  w1 w2  top1 top2  idleT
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
#define OTC1 " addiu $at, $a0, 0\n sw $at, 0x10E0($t0)\n addiu $at, $a1, 0\n sw $at, 0x10E4($t0)\n lui $at, 0x1100\n ori $at, $at, 2\n sw $at, 0x10E8($t0)\n"
#define M2 " addiu $at, $a2, 0\n sw $at, 0x10E0($t0)\n"
#define B2 " addiu $at, $a3, 0\n sw $at, 0x10E4($t0)\n"
#define C2 " lui $at, 0x1100\n ori $at, $at, 2\n sw $at, 0x10E8($t0)\n"
#define RD(name, X, V) extern "C" uint32_t name(uint32_t, uint32_t, uint32_t, uint32_t); \
  __asm__(".set push\n.set noreorder\n.set noat\n.text\n.balign 16\n.global " #name "\n" #name ":\n" \
    " lui $t0, 0x1F80\n lhu $t3, 0x1120($t0)\n" OTC1 X V C2 " lw $v1, 0x1080($t0)\n nop\n lhu $t4, 0x1120($t0)\n" \
    " nop\n sll $t4, $t4, 16\n or $v0, $t4, $t3\n jr $ra\n nop\n.set pop\n");
RD(r00, "", M2 B2) RD(r01, " nop\n", M2 B2) RD(r02, " nop\n nop\n", M2 B2)
RD(r10, "", B2 M2) RD(r11, " nop\n", B2 M2) RD(r12, " nop\n nop\n", B2 M2)
typedef uint32_t (*rd_t)(uint32_t, uint32_t, uint32_t, uint32_t);
static const rd_t F[2][3] = { { r00, r01, r02 }, { r10, r11, r12 } };
static void fill() { for (int i = 0; i < TW; i++) { tab1[i] = PAT; tab2[i] = PAT; } }
static uint32_t idleT;
static void waitIdle(uint16_t t0) { idleT = 0xFFFF; for (int i = 0; i < 4000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(T2_COUNT); if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } } }
static int count(const uint32_t *t) { int n = 0; for (int i = 0; i < TW; i++) if (t[i] != PAT) n++; return n; }
int main() {
    printf("\ndma/dma-otc-read6\n");
    printf("Which of OTC 2's stores OTC 1 takes, fuzzer's form: S V v X x  t  w1 w2  top1 top2  idleT. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR); write32(DPCR, dpcr0 | 0x08000000u);
    pad[0] = 0;
    const uint32_t A1 = ((uint32_t)&tab1[TW - 2]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[TW - 2]) & 0xFFFFFF;
    for (int v = 0; v < 2; v++) for (int x = 0; x < 3; x++) {
        uint32_t res = 0;
        for (int rep = 0; rep < 2; rep++) { fill(); res = F[v][x](A1, 25, A2, 54); waitIdle((uint16_t)res); }
        printf("S V %d X %d  %u  %d %d  %06x %06x  %u\n", v, x, (unsigned)(uint16_t)((res >> 16) - (uint16_t)res), count(tab1), count(tab2),
               (unsigned)(tab1[TW - 2] & 0xFFFFFF), (unsigned)(tab2[TW - 2] & 0xFFFFFF), (unsigned)idleT);
    }
    write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read6: Done.\n");
    for (;;) VSync(0);
}
