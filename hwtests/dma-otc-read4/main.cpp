/*
 * dma/dma-otc-read4 - r2 900006-98 case 4 (OTC 25; OTC 54; lw DMA0 MADR) and its one-nop control at every eighth refresh phase (2026-12-04, the clock-map
 * session; main's ask through AngryEmpath: chase why that case's read waits).
 *
 * WHY. The case reads warm 141 on the SCPH-7001 inside the fuzz host but 80 in hwtests/dma-otc-read (X0 R0) on four consoles, and dma-otc-read3 put the
 * host's DPCR, DICR flag, zeroed DMA registers and display back with no effect (80 in every mix, 86 / 90 in two). The host starts every case at one
 * fixed Timer 2 phase mod 1,536 (wrap.s's burn), so at one refresh phase. OTC 1 writes RAM, so the refresh stretches it: the read right behind OTC 2's
 * start may land inside OTC 1's hold (it goes ahead of the queue) or just after it (behind the queue: it waits for OTC 2) by phase.
 * WHAT IT DOES. Interrupts off, COP2 on, DPCR channel 6 on: the refresh found (rfr-anchor's probe: Timer 2 at the system clock, the phase r0 of the
 * longest load), then for P = 0, 8 ... 248 and X 0 / 1: the trial run once (warm-up), Timer 2 aligned to the refresh phase r0 + P (rf_align), the
 * trial again - tables A5A5A5A5h first, OTC 1 (25), X, OTC 2 (54), lw DMA0 MADR at once, Timer 2 - and after it CHCR polled idle.
 *   P p X x  t  w1 w2  idleT
 * No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" {
uint32_t rf_probe(volatile uint16_t *t2, uint32_t target, volatile uint32_t *ramWord);
void rf_align(volatile uint16_t *t2, uint32_t target);
uint32_t rx0(uint32_t a1, uint32_t n1, uint32_t a2, uint32_t n2);
uint32_t rx1(uint32_t a1, uint32_t n1, uint32_t a2, uint32_t n2);
}
#define OTCF(MA, NB) " addiu $at, " MA ", 0\n sw $at, 0x10E0($t0)\n addiu $at, " NB ", 0\n sw $at, 0x10E4($t0)\n lui $at, 0x1100\n ori $at, $at, 2\n sw $at, 0x10E8($t0)\n"
#define RD(name, X) ".global " #name "\n" #name ":\n lui $t0, 0x1F80\n lhu $t3, 0x1120($t0)\n" OTCF("$a0", "$a1") X OTCF("$a2", "$a3") \
    " lw $v1, 0x1080($t0)\n lhu $t4, 0x1120($t0)\n nop\n sll $t4, $t4, 16\n or $v0, $t4, $t3\n jr $ra\n nop\n"
__asm__(
    ".text\n.set push\n.set noreorder\n.set noat\n"
    ".global rf_align\nrf_align:\n"
    "  lui $t7, 2\n"
    "1:\n  lhu $t0, 0($a0)\n  addiu $t7, $t7, -1\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  beqz $t7, 3f\n  sltiu $t2, $t1, 240\n  beqz $t2, 1b\n  nop\n"
    "  lhu $t0, 0($a0)\n  nop\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  addiu $t1, $t1, -16\n"
    "  bltz $t1, 3f\n  nop\n"
    "  sltiu $t2, $t1, 256\n  beqz $t2, 3f\n  nop\n"
    "  la $t3, 2f\n  sll $t1, $t1, 2\n  subu $t3, $t3, $t1\n  jr $t3\n  nop\n"
    "  .rept 256\n  nop\n  .endr\n"
    "2:\n3:\n  jr $ra\n  nop\n"
    ".global rf_probe\nrf_probe:\n"
    "  move $t9, $ra\n  jal rf_align\n  nop\n"
    "  lhu $t4, 0($a0)\n  lw $t5, 0($a2)\n  lhu $t6, 0($a0)\n  nop\n"
    "  subu $v0, $t6, $t4\n  andi $v0, $v0, 0xFFFF\n  jr $t9\n  nop\n"
    ".balign 16\n" RD(rx0, "") ".balign 16\n" RD(rx1, " nop\n")
    ".set pop\n");

#define T2C ((volatile uint16_t *)0x1F801120u)
#define T2MODE (*(volatile uint16_t *)0x1F801124u)
#define DPCR 0x1F8010F0u
#define PAT 0xA5A5A5A5u
#define TW 64
static uint32_t tab1[TW] __attribute__((aligned(16)));
static uint32_t pad[256];
static uint32_t tab2[TW] __attribute__((aligned(16)));
static volatile uint32_t probeWord;
static uint8_t tab[256];
static uint32_t probe() {
    for (int pass = 0; pass < 2; pass++)
        for (uint32_t p = 0; p < 256; p++) { const uint32_t tgt = (((uint32_t)*T2C + 600u) & 0xFF00u) | p; const uint32_t d = rf_probe(T2C, tgt & 0xFFFF, &probeWord); if (pass) tab[p] = d > 255 ? 255 : (uint8_t)d; }
    uint32_t best = 0; for (uint32_t p = 1; p < 256; p++) if (tab[p] > tab[best]) best = p;
    for (int i = 0; i < 255 && tab[(best + 255) & 255] == tab[best]; i++) best = (best + 255) & 255;
    return best;
}
typedef uint32_t (*rd_t)(uint32_t, uint32_t, uint32_t, uint32_t);
static const rd_t F[2] = { rx0, rx1 };
static void fill() { for (int i = 0; i < TW; i++) { tab1[i] = PAT; tab2[i] = PAT; } }
static uint32_t idleT;
static void waitIdle(uint16_t t0) { idleT = 0xFFFF; for (int i = 0; i < 4000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(0x1F801120u); if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } } }
static int count(const uint32_t *t) { int n = 0; for (int i = 0; i < TW; i++) if (t[i] != PAT) n++; return n; }

int main() {
    printf("\ndma/dma-otc-read4\n");
    printf("r2 900006-98 case 4 and its nop control at every eighth refresh phase: P p X x  t  w1 w2  idleT. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"((sr & ~1u) | 0x40000000u));
    const uint16_t m2 = T2MODE; T2MODE = 0;
    const uint32_t dpcr0 = read32(DPCR); write32(DPCR, dpcr0 | 0x08000000u);
    pad[0] = 0;
    const uint32_t A1 = ((uint32_t)&tab1[TW - 2]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[TW - 2]) & 0xFFFFFF;
    const uint32_t r0 = probe();
    printf("r0 %u\n", (unsigned)r0);
    for (uint32_t P = 0; P < 256; P += 8) for (int x = 0; x < 2; x++) {
        fill(); { const uint32_t r = F[x](A1, 25, A2, 54); waitIdle((uint16_t)r); }
        fill();
        const uint32_t tgt = ((((uint32_t)*T2C + 600u) & 0xFF00u) | ((r0 + P) & 0xFFu)) & 0xFFFF;
        rf_align(T2C, tgt);
        const uint32_t res = F[x](A1, 25, A2, 54);
        waitIdle((uint16_t)res);
        printf("P %u X %d  %u  %d %d  %u\n", (unsigned)P, x, (unsigned)(uint16_t)((res >> 16) - (uint16_t)res), count(tab1), count(tab2), (unsigned)idleT);
    }
    write32(DPCR, dpcr0); T2MODE = m2;
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read4: Done.\n");
    for (;;) VSync(0);
}
