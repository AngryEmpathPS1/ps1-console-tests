/*
 * gpu/gpu-mdec-cpu - HOW FAR DOES THE CPU GET WHILE DMA2 UPLOADS AND THE MDEC'S CHANNELS MOVE? (2026-12-26, the MDEC session, for clock-map's land_twochan; the owner is AngryEmpath).
 *
 * WHY. hwtests/gpu-a0mdec times FF9's column upload beside DMA0 and DMA1, four consoles; nothing says what the CPU does meanwhile. This core stops it for every MDEC block beside the upload. hwtests/mdec-cddma has this shape with DMA3.
 * WHAT IT DOES. gpu-a0mdec's upload (A0h 24 x 224, DMA2 SyncMode 1, 168 blocks of 16 words, FF9's display, from the vertical blanking) and its decode (16 macroblocks at 24 bpp): M 0 nothing else; M 5 the decode and DMA0, the upload at once;
 *   M 6 DMA0 and DMA1, the upload 3,000 cycles in. up 1 with the upload, up 0 without (DMA2's MADR stored in the CHCR's place). From that store on, in the same cached assembly:
 *   L  K turns of addiu / bnez / nop, no bus access at all, then one Timer 2 read: the cycles K turns took (3 a turn when nothing stops the CPU). K 200, 600, 1200.
 *   R  150 turns of a loop with one Timer 2 read a turn: all of it, and the longest time from one read to the next.
 * "L <m> up <u> K <k>: <cycles at 4 starts, 271 apart> busy <4 bits: bit 24 of CHCR2 behind the loop> d0 <words> d1 <words>" - the words DMA0 and DMA1 moved from the store to the loop's end, at each start;
 * "R <m> up <u>: <all>/<longest> at 4 starts d0 .. d1 ..". "A" lines: where the loops stand and the cache lines they fill; each case runs twice and prints the second. M 0 up 0 is the proof that the loop is cached: 3 K and the reads.
 * Every wait has a limit; the channels are stopped and the MDEC reset behind each case. No assertions. Run it here first: node hwtests/run.js gpu-mdec-cpu --raw
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <stdio.h>

#define R32(a) (*(volatile uint32_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))
#define T2 R16(0x1F801120u)
#define I_STAT R32(0x1F801070u)
#define GP0 R32(0x1F801810u)
#define GP1 R32(0x1F801814u)
#define MDEC_CMD R32(0x1F801820u)
#define MDEC_CTL R32(0x1F801824u)
#define D0_MADR R32(0x1F801080u)
#define D0_BCR  R32(0x1F801084u)
#define D0_CHCR R32(0x1F801088u)
#define D1_MADR R32(0x1F801090u)
#define D1_BCR  R32(0x1F801094u)
#define D1_CHCR R32(0x1F801098u)

#define NMB 16
static uint32_t in[NMB * 96];
static uint32_t out[NMB * 192];
static uint32_t buf[2688];

static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { const uint16_t t = T2; clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitReady() { const uint32_t t0 = now(); while ((GP1 & 0x14000000u) != 0x14000000u && now() - t0 < 4000000u) {} }
static void spin(uint32_t n) { const uint32_t t0 = now(); while (now() - t0 < n) {} }
static uint32_t g_d0, g_d1, g_busy, g_max;

static void mdecOff() {
    D0_CHCR = 0; D1_CHCR = 0;
    MDEC_CTL = 0x80000000u;
    spin(200);
}

/* the store, then K turns with no bus access, then Timer 2 */
extern "C" uint32_t loopL(volatile uint32_t *st, uint32_t v, uint32_t k, volatile uint16_t *t2);
extern "C" uint32_t loopR(volatile uint32_t *st, uint32_t v, uint32_t k, volatile uint16_t *t2);
__asm__(".set push\n.set noreorder\n.text\n.align 6\n.globl loopL\n.ent loopL\nloopL:\n"
        " lhu $t0, 0($a3)\n nop\n sw $a1, 0($a0)\n"
        "1: addiu $a2, $a2, -1\n bnez $a2, 1b\n nop\n"
        " lhu $v0, 0($a3)\n nop\n subu $v0, $v0, $t0\n jr $ra\n andi $v0, $v0, 0xFFFF\n.end loopL\n"
        ".align 6\n.globl loopR\n.ent loopR\nloopR:\n"
        " lhu $t0, 0($a3)\n move $t4, $zero\n move $t1, $t0\n sw $a1, 0($a0)\n"
        "2: lhu $t2, 0($a3)\n addiu $a2, $a2, -1\n subu $t3, $t2, $t1\n andi $t3, $t3, 0xFFFF\n move $t1, $t2\n"
        " sltu $t5, $t4, $t3\n beqz $t5, 3f\n nop\n move $t4, $t3\n"
        "3: bnez $a2, 2b\n nop\n"
        " subu $v0, $t1, $t0\n andi $v0, $v0, 0xFFFF\n sll $t4, $t4, 16\n jr $ra\n or $v0, $v0, $t4\n.end loopR\n.set pop\n");
/* one try: k 0 = loop R */
static uint32_t __attribute__((noinline)) one(uint32_t wait, int m, int up, uint32_t k) {
    waitReady();
    I_STAT = ~1u;
    { const uint32_t t0 = now(); while (!(I_STAT & 1u) && now() - t0 < 2000000u) {} }
    spin(wait);
    MDEC_CTL = 0x80000000u;
    D0_MADR = (uint32_t)in & 0xFFFFFFu; D0_BCR = ((NMB * 96u / 32u) << 16) | 32u;
    D1_MADR = (uint32_t)out & 0xFFFFFFu; D1_BCR = ((NMB * 192u / 32u) << 16) | 32u;
    GP1 = 0x04000000u; GP0 = 0x01000000u;
    GP0 = 0xA0000000u; GP0 = 24u; GP0 = (224u << 16) | 24u;
    GP1 = 0x04000002u;
    R32(0x1F8010A0u) = (uint32_t)buf & 0xFFFFFFu;
    R32(0x1F8010A4u) = 0x00A80010u;
    volatile uint32_t *const st = up ? (volatile uint32_t *)0x1F8010A8u : (volatile uint32_t *)0x1F8010A0u; const uint32_t v = up ? 0x01000201u : ((uint32_t)buf & 0xFFFFFFu);
    if (m == 5) { MDEC_CTL = 0x40000000u; MDEC_CMD = 0x30000000u | (NMB * 96u); D0_CHCR = 0x01000201u; }
    if (m == 6) { MDEC_CTL = 0x60000000u; D1_CHCR = 0x01000200u; MDEC_CMD = 0x30000000u | (NMB * 96u); D0_CHCR = 0x01000201u; spin(3000); }
    const uint32_t a0 = D0_MADR, a1 = D1_MADR;
    const uint32_t c = k ? loopL(st, v, k, &T2) : loopR(st, v, 150, &T2);
    const uint32_t b0 = D0_MADR, b1 = D1_MADR; g_busy = (R32(0x1F8010A8u) >> 24) & 1u;
    g_d0 = ((b0 - a0) & 0xFFFFFFu) >> 2; g_d1 = ((b1 - a1) & 0xFFFFFFu) >> 2;
    lastT = T2;
    { const uint32_t t0 = now(); while ((R32(0x1F8010A8u) & 0x01000000u) && now() - t0 < 40000u) {} }
    if (!up) { GP1 = 0x01000000u; }   /* the transfer never fed: dropped */
    R32(0x1F8010A8u) = 0;
    GP1 = 0x04000000u;
    mdecOff();
    return c;
}
int main() {
    printf("\ngpu/gpu-mdec-cpu\nThe CPU beside FF9's column upload by DMA2 and the MDEC's DMA0 and DMA1. No assertions.\n\n");
    for (uint32_t i = 0; i < 2688; i++) buf[i] = (i * 0x00010001u) ^ 0x7C1F03E0u;
    {
        uint16_t* hw = (uint16_t*)in; int n = 0;
        for (int b = 0; b < NMB * 6; b++) {
            hw[n++] = (uint16_t)((1 << 10) | ((b * 37) & 0xFF));
            for (int k = 1; k <= 30; k++) hw[n++] = (uint16_t)((((k + b) & 3) - 1) & 0x3FF);
            hw[n++] = 0xFE00;
        }
    }
    EnterCriticalSection();
    const uint16_t m2 = R16(0x1F801124u);
    const uint32_t dpcr0 = R32(0x1F8010F0u);
    R16(0x1F801124u) = 0;
    lastT = T2; clk = 0;
    R32(0x1F8010F0u) = 0x3B3BBBBBu;
    GP1 = 0x05000000u; GP1 = 0x06C58258u; GP1 = 0x0703E018u; GP1 = 0x08000011u; GP1 = 0x03000000u;
    GP0 = 0xE6000000u;
    mdecOff();
    static const int ms[3] = { 0, 5, 6 }; static const uint32_t ks[4] = { 200, 600, 1200, 0 };
    ExitCriticalSection();
    printf("A loopL %08x lines %02x.. loopR %08x lines %02x.. one %08x\n", (unsigned)(uint32_t)loopL, (unsigned)(((uint32_t)loopL >> 4) & 255), (unsigned)(uint32_t)loopR, (unsigned)(((uint32_t)loopR >> 4) & 255), (unsigned)(uint32_t)one);
    EnterCriticalSection();
    for (int i = 0; i < 3; i++) for (int up = 0; up < 2; up++) for (int q = 0; q < 4; q++) {
        uint32_t c[4], d0[4], d1[4], bz = 0;
        for (int pass = 0; pass < 2; pass++) { bz = 0; for (uint32_t j = 0; j < 4; j++) { c[j] = one(2000u + 271u * j, ms[i], up, ks[q]); d0[j] = g_d0; d1[j] = g_d1; bz = bz * 10 + g_busy; } }
        ExitCriticalSection();
        if (ks[q]) printf("L %d up %d K %u: %u %u %u %u busy %04u", ms[i], up, (unsigned)ks[q], (unsigned)c[0], (unsigned)c[1], (unsigned)c[2], (unsigned)c[3], (unsigned)bz);
        else printf("R %d up %d: %u/%u %u/%u %u/%u %u/%u busy %04u", ms[i], up, (unsigned)(c[0] & 0xFFFF), (unsigned)(c[0] >> 16), (unsigned)(c[1] & 0xFFFF), (unsigned)(c[1] >> 16), (unsigned)(c[2] & 0xFFFF), (unsigned)(c[2] >> 16), (unsigned)(c[3] & 0xFFFF), (unsigned)(c[3] >> 16), (unsigned)bz);
        printf(" d0 %u %u %u %u d1 %u %u %u %u\n", (unsigned)d0[0], (unsigned)d0[1], (unsigned)d0[2], (unsigned)d0[3], (unsigned)d1[0], (unsigned)d1[1], (unsigned)d1[2], (unsigned)d1[3]);
        EnterCriticalSection();
    }
    mdecOff();
    R32(0x1F8010F0u) = dpcr0;
    R16(0x1F801124u) = m2;
    ExitCriticalSection();
    printf("\ngpu/gpu-mdec-cpu: Done.\n");
    for (;;) VSync(0);
}
