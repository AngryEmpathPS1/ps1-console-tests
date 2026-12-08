/*
 * gpu/gpu-a0-dma - does a polygon fed by DMA right behind a DMA-fed GP0(A0h) upload lose its first parameter, as one stored by the CPU
 * does? Where the upload ends in its block, block against linked list, and CPU / DMA mixed. (the GPU session, 2026-12-08; the SCPH-7001
 * scoreboard r3 on v0.377.415)
 *
 * WHY. hwtests/gpu-a0-lose..lose5 (seven consoles): a polygon whose command word the CPU stores within 3 cycles of a CPU-fed upload's last
 * data word (4 when that word begins a row) loses its first parameter. The scoreboard's 900011-81 shrank to ONE DMA2 - two blocks of 16:
 * a textured quad, an upload of 5 x 2, a gouraud quad, nops - and the console's dump is the emulator's with the gouraud quad's first
 * parameter left out, word for word; every r3 / r4 case of that shape misses on a core that loses it only behind CPU stores. How the DMA's
 * own pace, its block edges and a linked list's node reads move that is the question.
 *
 * WHAT IT DOES. gpu-a0-lose5's frame: the fuzz host's drawing state (area (0,256)-(127,319), offset (0,256)), the area filled with 2108h;
 * then per row, an upload at (100,300) and lose4's flat quad (5 words), the display off (d 0) then on (d 1), two passes:
 *   B s p   ONE DMA2 in SyncMode 1, blocks of 16: GP0 nops, the upload (s 0: 4 x 1, two data words; s 1: 2 x 1, one) with its last data
 *           word at word p of the list (p 15 the first block's last word, 16 the second block's first), then the quad, nops to the block
 *   G k     one block: the 4 x 1 upload at words 0-4, k GP0 nops, the quad
 *   L m     linked list (SyncMode 2): m 0 upload + quad in one node; m 1 the upload's node, then the quad's; m 2 the upload's node, an
 *           empty node, the quad's; m 3 the upload and the quad's command word in one node, its four vertices in the next
 *   M m     m 0 the upload stored by the CPU, then the CHCR store of a one-block DMA holding the quad; m 1 the upload alone by DMA, the
 *           CPU stores the quad once CHCR2 reads idle
 *   Q q     the quad alone, stored by the CPU: q 0 whole, q 1 its first parameter left out (the reference n of each)
 * 20,000 cycles later: stuck = GPUSTAT bit 26 clear; GP1(01h); the area read back.
 *
 * READ IT LIKE THIS. d <row> n stuck: n the area's halfwords not 2108h, the upload's included (4 for s 0, 2 for s 1). A row reading as
 * Q 1 plus the upload lost the quad's first parameter; as Q 0 plus the upload kept it. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-a0-dma.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define DPCR  0x1F8010F0u
#define MADR2 0x1F8010A0u
#define BCR2  0x1F8010A4u
#define CHCR2 0x1F8010A8u

static const uint32_t QUAD[5] = { 0x283A0785u, 0x0008004Au, 0x00270011u, 0x0027007Bu, 0x001C0030u };   /* lose4's c 0 (900012-53's) */
static const uint32_t UP[2][5] = { { 0xA0000000u, (300u << 16) | 100u, (1u << 16) | 4u, 0x5D5D7C98u, 0x3B1C6226u },   /* s 0: 4 x 1 */
                                   { 0xA0000000u, (300u << 16) | 100u, (1u << 16) | 2u, 0x3C68E968u, 0u } };          /* s 1: 2 x 1 */
static uint32_t buf[48] __attribute__((aligned(16)));
static uint32_t nodes[24] __attribute__((aligned(16)));

static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void dmaIdle() { for (int i = 0; i < 200000 && (read32(CHCR2) & 0x01000000u); i++) {} if (read32(CHCR2) & 0x01000000u) write32(CHCR2, 0); }

static void display(int on, uint32_t pal) {   /* as gpu-a0-lose5: the fuzz host's display on, or off */
    if (on) {
        write32(GP1, 0x05000000u);
        write32(GP1, 0x06000000u | (0xC60u << 12) | 0x260u);
        write32(GP1, pal ? (0x07000000u | (0x113u << 10) | 0x23u) : (0x07000000u | (0x100u << 10) | 0x10u));
        write32(GP1, 0x08000001u | (pal << 3));
        write32(GP1, 0x03000000u);
    } else {
        write32(GP1, 0x03000001u);
        write32(GP1, 0x08000000u | (pal << 3));
    }
}
static void prep() {
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP0, 0x01000000u); write32(GP0, 0x03000000u); write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xE1000012u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (319u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    gpuIdle();
    write32(GP0, 0x02404040u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    gpuIdle();
}
static void finish(uint32_t *n, int *stuck) {
    waitT2(20000);
    *stuck = (read32(GP1) & 0x04000000u) ? 0 : 1;
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    waitT2(2000);
    gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    uint32_t c = 0;
    for (int j = 0; j < 64 * 64; j++) { const uint32_t v = read32(GP0); if ((v & 0xFFFF) != 0x2108u) c++; if ((v >> 16) != 0x2108u) c++; }
    *n = c;
}
/* one DMA2 in SyncMode 1 of buf[0..len) in blocks of 16 (len a multiple of 16, or under 16: one block of len) */
static void block(int len) {
    write32(GP1, 0x04000002u);
    write32(MADR2, (uint32_t)buf & 0xFFFFFCu);
    write32(BCR2, len > 16 ? (((uint32_t)len / 16u) << 16) | 16u : (1u << 16) | (uint32_t)len);
    write32(CHCR2, 0x01000201u);
    dmaIdle();
}
static void list() {
    write32(GP1, 0x04000002u);
    write32(MADR2, (uint32_t)nodes & 0xFFFFFCu);
    write32(BCR2, 0);
    write32(CHCR2, 0x01000401u);
    dmaIdle();
}
static int put(int at, const uint32_t *w, int n) { for (int i = 0; i < n; i++) buf[at + i] = w[i]; return at + n; }
static int pad16(int at) { const int e = at > 16 ? (at + 15) & ~15 : 16; while (at < e) buf[at++] = 0; return e; }

static void row(int t, int a, int b) {
    if (t == 'B') {                                      /* a = s, b = p */
        const int nd = a ? 1 : 2, lead = b - (3 + nd - 1);
        int at = 0; for (int i = 0; i < lead; i++) buf[at++] = 0;
        at = put(at, UP[a], 3 + nd); at = put(at, QUAD, 5); block(pad16(at));
    } else if (t == 'G') {
        int at = put(0, UP[0], 5); for (int i = 0; i < a; i++) buf[at++] = 0; at = put(at, QUAD, 5); block(pad16(at));
    } else if (t == 'L') {
        const uint32_t base = (uint32_t)nodes & 0xFFFFFCu;
        int at = 0;
        #define NODE(n, nextAt) nodes[at] = ((uint32_t)(n) << 24) | ((nextAt) < 0 ? 0xFFFFFFu : (base + 4u * (uint32_t)(nextAt)))
        if (a == 0) { NODE(10, -1); for (int i = 0; i < 5; i++) nodes[1 + i] = UP[0][i]; for (int i = 0; i < 5; i++) nodes[6 + i] = QUAD[i]; }
        else if (a == 1) { NODE(5, 8); for (int i = 0; i < 5; i++) nodes[1 + i] = UP[0][i]; at = 8; NODE(5, -1); for (int i = 0; i < 5; i++) nodes[9 + i] = QUAD[i]; }
        else if (a == 2) { NODE(5, 8); for (int i = 0; i < 5; i++) nodes[1 + i] = UP[0][i]; at = 8; NODE(0, 12); at = 12; NODE(5, -1); for (int i = 0; i < 5; i++) nodes[13 + i] = QUAD[i]; }
        else { NODE(6, 8); for (int i = 0; i < 5; i++) nodes[1 + i] = UP[0][i]; nodes[6] = QUAD[0]; at = 8; NODE(4, -1); for (int i = 0; i < 4; i++) nodes[9 + i] = QUAD[1 + i]; }
        #undef NODE
        list();
    } else if (t == 'M') {
        if (a == 0) {
            put(0, QUAD, 5);
            write32(GP1, 0x04000002u); write32(MADR2, (uint32_t)buf & 0xFFFFFCu); write32(BCR2, (1u << 16) | 5u);
            for (int i = 0; i < 5; i++) write32(GP0, UP[0][i]);
            write32(CHCR2, 0x01000201u);
            dmaIdle();
        } else {
            put(0, UP[0], 5); block(5);
            write32(GP1, 0x04000000u);
            for (int i = 0; i < 5; i++) write32(GP0, QUAD[i]);
        }
    } else {
        write32(GP0, QUAD[0]); for (int i = a ? 2 : 1; i < 5; i++) write32(GP0, QUAD[i]);
    }
}

int main() {
    printf("\ngpu/gpu-a0-dma\n");
    printf("d t a b n stuck: B s p one DMA2 (blocks of 16): an upload (s 0 4 x 1, s 1 2 x 1) at (100,300) whose last data word is list word\n");
    printf("p, then lose4's quad; G k one block, k GP0 nops between; L m linked list (0 one node, 1 two, 2 an empty node between, 3 the\n");
    printf("quad's command with the upload, its vertices in the next node); M 0 the upload by CPU, the quad by DMA, M 1 the reverse; Q q the\n");
    printf("quad alone (q 1 its first parameter left out). d 0 display off, 1 on. n the area's halfwords not the fill. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(DPCR, read32(DPCR) | 0x00000800u);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    uint32_t n; int stuck;
    for (int pass = 0; pass < 2; pass++)
        for (int d = 0; d < 2; d++) {
            display(d, pal);
            for (int s = 0; s < 2; s++) for (int p = s ? 3 : 4; p <= (s ? 19 : 20); p++) { prep(); row('B', s, p); finish(&n, &stuck); printf("%d B %d %d %u %d\n", d, s, p, (unsigned)n, stuck); }
            for (int k = 0; k <= 6; k++) { prep(); row('G', k, 0); finish(&n, &stuck); printf("%d G %d 0 %u %d\n", d, k, (unsigned)n, stuck); }
            for (int m = 0; m < 4; m++) { prep(); row('L', m, 0); finish(&n, &stuck); printf("%d L %d 0 %u %d\n", d, m, (unsigned)n, stuck); }
            for (int m = 0; m < 2; m++) { prep(); row('M', m, 0); finish(&n, &stuck); printf("%d M %d 0 %u %d\n", d, m, (unsigned)n, stuck); }
            for (int q = 0; q < 2; q++) { prep(); row('Q', q, 0); finish(&n, &stuck); printf("%d Q %d 0 %u %d\n", d, q, (unsigned)n, stuck); }
        }
    display(0, pal);
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-a0-dma: Done.\n");
    for (;;) VSync(0);
}
