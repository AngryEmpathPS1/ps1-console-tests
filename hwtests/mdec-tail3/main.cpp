/*
 * mdec/mdec-tail3 - the last 260 cycles of a DMA1 run on mdec-tail2's own picture, ONE status read a try, 3 cycles apart
 * (2026-12-23, the MDEC session; the owner is AngryEmpath; docs/status-pending/mdec.md "The end of a DMA1 run").
 *
 * WHY. hwtests/mdec-tail2 polls every ~109 cycles: at 24 bpp it shows "block 4, output not empty, bit 27 down" with K 1 block behind the
 * picture (2 tries of 2) and never with K 2-7. hwtests/mdec-y12pad / y12pad2 (6-cycle steps, one padded DC-only macroblock) show that state
 * for ~46 cycles before DMA1's last block whatever stands behind it. Is K 1 different, or did the poll step over the others? And how long
 * is the state at 15 bpp, which no fine log covers?
 *
 * WHAT. mdec-tail2's stream (8 macroblocks, K blocks of DC and end behind, FE00h to 32 words), DMA0 for all of it, DMA1 (bs 32) for the 8
 * macroblocks. First DMA1's end is found by polling its CHCR (E, rough). Then one try a delay: a register-only countdown from the command
 * (it touches no bus), one read of MDEC1, one of DMA1's CHCR, the clock. Each try twice, the second (warm) kept. From E - 260 to E + 90 in
 * steps of 3 cycles, then to E + 700 in steps of 30. Rows 24 and 15 bpp, K 0, 1, 2, 6.
 *   R <bits> K <k> E <rough end>: T:status-top:busy ...   printed where the status or the busy bit changes
 * Every wait is bounded. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-tail3 --raw`. FORECAST.md is committed before any console run.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define VR32(a) (*(volatile uint32_t *)(0xA0000000u | (a)))
#define T2 (*(volatile uint16_t *)0xBF801120)
#define T2_MODE  0x1F801124u
#define DPCR     0x1F8010F0u
#define MADR0    0x1F801080u
#define BCR0     0x1F801084u
#define CHCR0    0x1F801088u
#define MADR1    0x1F801090u
#define BCR1     0x1F801094u
#define CHCR1    0x1F801098u
#define MDEC0    0x1F801820u
#define MDEC1    0x1F801824u

static const int MBS = 8, BLOCKS = MBS * 6;
static uint16_t rl[2048] __attribute__((aligned(4)));
static uint32_t out[MBS * 192] __attribute__((aligned(4)));
static uint32_t quant[32] __attribute__((aligned(4)));
static int16_t scale[64] __attribute__((aligned(4)));
static uint32_t words, g_depth, g_outw;

/* mdec-tail2's picture data, unchanged. */
static void makeStream(int extraBlocks) {
    int n = 0;
    for (int b = 0; b < BLOCKS; b++) {
        rl[n++] = (uint16_t)(0x0800 | ((b * 17) & 0x1FF));
        for (int i = 0; i < 4; i++) rl[n++] = (uint16_t)(((i & 3) << 10) | ((b + i * 5) & 0x3F));
        rl[n++] = 0xFE00;
    }
    for (int b = 0; b < extraBlocks; b++) { rl[n++] = 0x0DFF; rl[n++] = 0xFE00; }
    uint32_t w = (uint32_t)(n + 1) / 2;
    w = (w + 31) & ~31u;
    for (uint32_t i = (uint32_t)n; i < w * 2; i++) rl[i] = 0xFE00;
    words = w;
}
static void waitDone(uint32_t chcr) { uint32_t g = 0; while ((VR32(chcr) & 0x01000000u) && ++g < 20000) { } }
static void resetMdec() {
    VR32(CHCR0) = 0; VR32(CHCR1) = 0;
    VR32(MDEC1) = 0x80000000u;
    VR32(MDEC1); VR32(MDEC1); VR32(MDEC1); VR32(MDEC1);
    VR32(MDEC1) = 0x60000000u;
}
static void loadTables() {
    resetMdec();
    VR32(MDEC0) = 0x40000001u;
    VR32(MADR0) = (uint32_t)quant & 0x1FFFFFu; VR32(BCR0) = (1u << 16) | 32u; VR32(CHCR0) = 0x01000201u;
    waitDone(CHCR0);
    VR32(MDEC0) = 0x60000000u;
    VR32(MADR0) = (uint32_t)scale & 0x1FFFFFu; VR32(BCR0) = (1u << 16) | 32u; VR32(CHCR0) = 0x01000201u;
    waitDone(CHCR0);
}
/* mdec-tail2's order: DMA1 armed, the command, DMA0; the clock is read right before the command */
static inline __attribute__((always_inline)) uint16_t start() {
    VR32(MADR1) = (uint32_t)out & 0x1FFFFFu;
    VR32(BCR1) = ((g_outw / 32) << 16) | 32u;
    VR32(CHCR1) = 0x01000200u;
    VR32(MADR0) = (uint32_t)rl & 0x1FFFFFu;
    VR32(BCR0) = ((words / 32) << 16) | 32u;
    const uint16_t t0 = T2;
    VR32(MDEC0) = 0x30000000u | g_depth | (words & 0xFFFFu);
    VR32(CHCR0) = 0x01000201u;
    return t0;
}
static uint32_t __attribute__((noinline)) findEnd() {
    resetMdec();
    const uint16_t t0 = start();
    uint32_t g = 0; while ((VR32(CHCR1) & 0x01000000u) && ++g < 8000) { }
    const uint16_t t1 = T2;
    return g >= 8000 ? 0 : (uint16_t)(t1 - t0);
}
static uint32_t a_T, a_s, a_b;
static void __attribute__((noinline)) one(uint32_t d) {
    resetMdec();
    const uint16_t t0 = start();
    __asm__ volatile(".set noreorder\n 1: addiu %0, %0, -1\n bnez %0, 1b\n nop\n.set reorder" : "+r"(d) : : "memory");
    const uint32_t s = VR32(MDEC1);
    const uint32_t b = VR32(CHCR1);
    const uint16_t t1 = T2;
    a_T = (uint16_t)(t1 - t0); a_s = s >> 16; a_b = (b >> 24) & 1;
}
static void row(const char* name, int k) {
    makeStream(k);
    findEnd(); const uint32_t e = findEnd();
    printf("R %s K %d E %u:", name, k, (unsigned)e);
    if (e < 2000) { printf(" DMA1 never ended\n"); return; }
    uint32_t ls = 0xFFFFFFFFu, lb = 2;
    for (int32_t at = -260; at < 700; at += at < 90 ? 3 : 30) {
        const uint32_t d = (e + at) / 3;
        one(d); one(d);
        if (a_s != ls || a_b != lb) { printf(" %u:%04x:%u", (unsigned)a_T, (unsigned)a_s, (unsigned)a_b); ls = a_s; lb = a_b; }
    }
    printf("\n");
}

int main() {
    initVideo(320, 240);
    printf("\nmdec/mdec-tail3\n");
    printf("The end of a DMA1 run on mdec-tail2's picture, one status read a try, 3 cycles apart; T:status-top:DMA1 busy where either changes. No assertions.\n\n");
    for (int i = 0; i < 32; i++) quant[i] = 0x10101010u;
    for (int i = 0; i < 64; i++) scale[i] = (int16_t)(i == 0 ? 0x5A82 : (i % 9 == 0 ? 0x4000 : 0));
    static const int KS[4] = { 0, 1, 2, 6 };
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    VR32(DPCR) = VR32(DPCR) | 0x88u;
    loadTables();
    for (int s = 0; s < 2; s++) {
        g_depth = s ? 0x08000000u : 0u;   /* 30000000h: decode, 24 bpp; 38000000h: 15 bpp */
        g_outw = (uint32_t)MBS * (s ? 128 : 192);
        for (int i = 0; i < 4; i++) row(s ? "15" : "24", KS[i]);
    }
    resetMdec();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nmdec/mdec-tail3: Done.\n");
    for (;;) {}   /* park after Done. */
}
