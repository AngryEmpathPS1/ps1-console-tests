/*
 * dma/dma-otc-read3 - the fuzz host's surroundings put back around r2 900006-98's case 4, one piece at a time (2026-12-04, the clock-map session; main's
 * ask through AngryEmpath: chase why that case's read waits).
 *
 * WHY. `OTC 25; OTC 54; lw DMA0 MADR` (r2 900006-98 case 4, a8da660c1) reads warm 141 on the SCPH-7001 inside the fuzz host, but the same code in
 * hwtests/dma-otc-read (its X 0 R 0 row) reads 80 on the 7001, 9001, 7501-u2 and 5501-u2 - the read waits for the queued OTC 2 in the host and not in
 * the test. On this core the machine at the read is the same in both (experiments/clockmap/twarm: the hold, the queue, the take) but for what the host
 * set: DPCR 08089899h (channel 4 on too) where the test had 08009899h, DICR 84840000h (a pending DMA2 flag and the master flag) where it had 00840000h,
 * DMA0 / 1 / 4 / 6's registers zeroed, the display off.
 * WHAT IT DOES. Warm (each trial twice, the second kept; both tables A5A5A5A5h first), COP2 on: context C (bits, set before the trial, put back after):
 * 1 DPCR 08089899h; 2 DICR 00848000h (the force bit: the master flag set, as the host's) then 00840000h; 4 DMA0 / 1 / 4 / 6 MADR / BCR / CHCR zeroed;
 * 8 the display off (GP1(03h) 1). Then OTC 1 (25), X (0 none, 1 nop), OTC 2 (54) in the console fuzzer's form and at once lw DMA0 MADR; Timer 2.
 *   C c X x  t  w1 w2  idleT  dicr
 * t from just before OTC 1's first store to just after the read; dicr the DICR after the trial. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define PAT 0xA5A5A5A5u
#define TW 64

static uint32_t tab1[TW] __attribute__((aligned(16)));
static uint32_t pad[256];
static uint32_t tab2[TW] __attribute__((aligned(16)));

#define OTCF(MA, NB) " addiu $at, " MA ", 0\n sw $at, 0x10E0($t0)\n addiu $at, " NB ", 0\n sw $at, 0x10E4($t0)\n lui $at, 0x1100\n ori $at, $at, 2\n sw $at, 0x10E8($t0)\n"
#define RD(name, X) extern "C" uint32_t name(uint32_t a1, uint32_t n1, uint32_t a2, uint32_t n2); \
  __asm__(".set push\n.set noreorder\n.set noat\n.text\n.balign 16\n.global " #name "\n" #name ":\n" \
    " lui $t0, 0x1F80\n lhu $t3, 0x1120($t0)\n" OTCF("$a0", "$a1") X OTCF("$a2", "$a3") " lw $v1, 0x1080($t0)\n" \
    " lhu $t4, 0x1120($t0)\n nop\n sll $t4, $t4, 16\n or $v0, $t4, $t3\n jr $ra\n nop\n.set pop\n");
RD(rx0, "") RD(rx1, " nop\n")
typedef uint32_t (*rd_t)(uint32_t, uint32_t, uint32_t, uint32_t);
static const rd_t F[2] = { rx0, rx1 };

static void fill() { for (int i = 0; i < TW; i++) { tab1[i] = PAT; tab2[i] = PAT; } }
static uint32_t idleT;
static void waitIdle(uint16_t t0) { idleT = 0xFFFF; for (int i = 0; i < 4000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(T2_COUNT); if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } } }
static int count(const uint32_t *t) { int n = 0; for (int i = 0; i < TW; i++) if (t[i] != PAT) n++; return n; }

int main() {
    printf("\ndma/dma-otc-read3\n");
    printf("r2 900006-98 case 4 with the host's surroundings, one piece at a time: C c X x  t  w1 w2  idleT  dicr. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR), gs0 = read32(0x1F801814u);
    pad[0] = 0;
    const uint32_t A1 = ((uint32_t)&tab1[TW - 2]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[TW - 2]) & 0xFFFFFF;
    for (int c = 0; c < 16; c++) for (int x = 0; x < 2; x++) {
        write32(DPCR, (c & 1) ? 0x08089899u : (dpcr0 | 0x08000000u));
        if (c & 2) { write32(DICR, 0x00848000u); write32(DICR, 0x00840000u); } else write32(DICR, dicr0 & 0x00FFFFFFu);
        if (c & 4) { static const uint32_t zch[4] = { 0, 1, 4, 6 }; for (int i = 0; i < 4; i++) { const uint32_t b = 0x1F801080u + zch[i] * 16; write32(b, 0); write32(b + 4, 0); write32(b + 8, 0); } }
        write32(0x1F801814u, (c & 8) ? 0x03000001u : 0x03000000u);
        uint32_t res = 0;
        for (int rep = 0; rep < 2; rep++) { fill(); res = F[x](A1, 25, A2, 54); waitIdle((uint16_t)res); }
        const uint16_t t0 = (uint16_t)res, t1 = (uint16_t)(res >> 16);
        printf("C %d X %d  %u  %d %d  %u  %08x\n", c, x, (unsigned)(uint16_t)(t1 - t0), count(tab1), count(tab2), (unsigned)idleT, (unsigned)read32(DICR));
    }
    write32(DPCR, dpcr0); write32(DICR, dicr0 & 0x00FFFFFFu); write32(0x1F801814u, (gs0 & 0x00800000u) ? 0x03000001u : 0x03000000u);
    write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read3: Done.\n");
    for (;;) VSync(0);
}
