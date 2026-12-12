/*
 * mdec/mdec-tailk3m - mdec-tail's K 3 (a picture of 8 macroblocks, 3 blocks of a ninth behind it), then the second picture with its
 * MDEC0 command written a swept distance after DMA1 is armed, or BEFORE it (2026-12-12, the MDEC session; the owner is AngryEmpath).
 *
 * WHY. mdec-tail's K 3 row: the console finishes the second picture 8 of 8. The second picture arms DMA1 first; DMA1 takes the 45
 * words the ninth macroblock's Y1 left in the output FIFO, and the command follows. A command written while a Y stage still has words
 * to put out is lost (src, land_mdectail...), and the picture hangs. experiments/mdec1/_mkrelease.js hung here at one port-hold value
 * and not the next (STATUS "mdec-y12gap" addendum 4). This asks the console how much room it has: how soon after DMA1's arming the
 * command may come and still be taken, and whether one written before the arming is lost.
 *
 * WHAT IT DOES. K 3 and K 0 (the control), 24 bits, mdec-tail's stream. The second picture: DMA1 armed, then D passes of an empty loop,
 * then the command, DMA0 as before; D = -1 writes the command first and arms DMA1 after it. Per D: done / hung over 4 tries, the
 * cycles from the CHCR1 write to the MDEC0 write (timer 2, system clock), and the status after a hang.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-tailk3m`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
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

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitCycles(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static const int MBS = 8, BLOCKS = MBS * 6;
static uint16_t rl[2048] __attribute__((aligned(4)));
static uint32_t out[MBS * 192] __attribute__((aligned(4)));
static uint32_t quant[32] __attribute__((aligned(4)));
static int16_t scale[64] __attribute__((aligned(4)));
static uint32_t words;

/* Picture data: each block a DC, a few run-levels and the end code, then FE00h to the padded length. */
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

static bool waitDone(uint32_t chcr, uint32_t limit) {
    for (uint32_t t0 = now(); now() - t0 < limit;) if (!(read32(chcr) & 0x01000000u)) return true;
    return false;
}

static volatile uint32_t g_gap;
/* The second picture with its command D loop passes after DMA1's arming (D < 0: the command first). */
static void startPicture2(uint32_t depthBits, uint32_t outWords, int d) {
    write32(MADR1, (uint32_t)out & 0x1FFFFFu);
    write32(BCR1, ((outWords / 32) << 16) | 32u);
    if (d < 0) { write32(MDEC0, 0x30000000u | depthBits | (words & 0xFFFFu)); write32(CHCR1, 0x01000200u); g_gap = 0; }
    else {
        const uint16_t t0 = read16(T2_COUNT);
        write32(CHCR1, 0x01000200u);
        for (volatile int i = 0; i < d; i++) {}
        write32(MDEC0, 0x30000000u | depthBits | (words & 0xFFFFu));
        g_gap = (uint16_t)(read16(T2_COUNT) - t0);
    }
    write32(MADR0, (uint32_t)rl & 0x1FFFFFu);
    write32(BCR0, ((words / 32) << 16) | 32u);
    write32(CHCR0, 0x01000201u);
}
/* One picture as StrPlayer starts one. */
static void startPicture(uint32_t depthBits, uint32_t outWords) {
    write32(MADR1, (uint32_t)out & 0x1FFFFFu);
    write32(BCR1, ((outWords / 32) << 16) | 32u);
    write32(CHCR1, 0x01000200u);
    write32(MDEC0, 0x30000000u | depthBits | (words & 0xFFFFu));
    write32(MADR0, (uint32_t)rl & 0x1FFFFFu);
    write32(BCR0, ((words / 32) << 16) | 32u);
    write32(CHCR0, 0x01000201u);
}

static void resetAll() {
    write32(CHCR0, 0); write32(CHCR1, 0);
    write32(MDEC1, 0x80000000u);
    waitCycles(40);
    write32(MDEC1, 0x60000000u);
    write32(MDEC0, 0x40000001u);
    write32(MADR0, (uint32_t)quant & 0x1FFFFFu); write32(BCR0, (1u << 16) | 32u); write32(CHCR0, 0x01000201u);
    waitDone(CHCR0, 20000);
    write32(MDEC0, 0x60000000u);
    write32(MADR0, (uint32_t)scale & 0x1FFFFFu); write32(BCR0, (1u << 16) | 32u); write32(CHCR0, 0x01000201u);
    waitDone(CHCR0, 20000);
}

static const int DS[] = { -1, 0, 1, 2, 4, 8, 16, 32 };
static const int ND = sizeof(DS) / sizeof(DS[0]), TRIES = 4;
struct Row { int k, d, ok, hung; uint32_t gap, after; };
static Row rows[2 * ND];

static void sweep() {
    int n = 0;
    for (int kk = 0; kk < 2; kk++) {
        const int k = kk == 0 ? 3 : 0;
        makeStream(k);
        for (int di = 0; di < ND; di++) {
            Row& r = rows[n++]; r.k = k; r.d = DS[di]; r.ok = r.hung = 0; r.gap = 0; r.after = 0;
            for (int t = 0; t < TRIES; t++) {
                resetAll();
                startPicture(0x10000000u, MBS * 192);
                if (!waitDone(CHCR1, 67737u)) continue;
                waitCycles(2000);
                startPicture2(0x10000000u, MBS * 192, DS[di]);
                r.gap = g_gap;
                if (waitDone(CHCR1, 67737u)) r.ok++;
                else { if (!r.hung) r.after = read32(MDEC1); r.hung++; }
            }
        }
    }
}

int main() {
    initVideo(320, 240);
    printf("\nmdec/mdec-tailk3m\n");
    printf("K 3 / K 0, 24 bits: the second picture's command D loop passes after DMA1's arming (-1: before it). %d tries each.\n\n", TRIES);
    for (int i = 0; i < 32; i++) quant[i] = 0x10101010u;
    for (int i = 0; i < 64; i++) scale[i] = (int16_t)(i == 0 ? 0x5A82 : (i % 9 == 0 ? 0x4000 : 0));
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(DPCR, read32(DPCR) | 0x88u);
    sweep();
    write32(CHCR0, 0); write32(CHCR1, 0);
    write32(MDEC1, 0x80000000u);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int i = 0; i < 2 * ND; i++)
        printf("  K %d D %3d: gap %4u cycles; second picture done %d hung %d  status %08x\n", rows[i].k, rows[i].d, (unsigned)rows[i].gap, rows[i].ok, rows[i].hung, (unsigned)rows[i].after);
    printf("\nmdec/mdec-tailk3m: Done.\n");
    for (;;) {}   /* park after Done. */
}
