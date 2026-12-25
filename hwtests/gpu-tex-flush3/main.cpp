/*
 * gpu-tex-flush3: DOES A TEXTURE PAGE CHANGE SENT BY A DMA LINKED LIST EMPTY THE CACHE as one written to GP0 by the CPU does?
 *
 * WHY. hwtests/gpu-tex-flush2 on the PSone, the SCPH-7501 and the SCPH-7001 (the same bytes): the game's own GP0(E1h) 020Bh
 * and back to 0089h, WRITTEN BY THE CPU, leaves a cached 8-bit sprite of page 9 cold - this core's rule, row for row. The
 * console fuzzer's replay of the same game window (hwtests/gpu-replay, three consoles) keeps that sprite cached behind the
 * same two page words and nine 4-bit sprites - sent by a DMA2 LINKED LIST. The same words, two ways in.
 *
 * WHAT. gpu-tex-flush2's cached 8-bit 48x16 sprite of page 9 (E1 0089h), then, before it is timed:
 *   warm / cold                     as before
 *   cpu 020B        E1 020Bh, E1 0089h by the CPU (gpu-tex-flush2's row)
 *   dma 020B        the same two words in one linked-list node, by DMA2 (CHCR 01000401h)
 *   dma 2 nodes     E1 020Bh in one node, E1 0089h in the next
 *   dma+spr         E1 020Bh, a 4-bit 16x16 sprite on other cache lines, E1 0089h - three nodes (the game's shape)
 *   dma 008D        E1 008Dh (page 13, 8-bit) and back, one node
 *   dma / cpu       E1 020Bh by the list, E1 0089h by the CPU        cpu / dma    the other way round
 *   dma same        E1 0089h alone by the list (a list that changes nothing)
 * Three times each. No assertions.
 *
 * READ IT. ~438 keeps the sprite's lines, ~1,379 loses them.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-tex-flush3 --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T0_COUNT 0x1F801100u
#define T0_MODE  0x1F801104u
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define I_STAT   0x1F801070u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static uint32_t clk; static uint16_t lastT;
static uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static void waitReady() { const uint32_t t0 = now(); while ((read32(GP1) & 0x14000000u) != 0x14000000u && now() - t0 < 4000000u) {} }
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }

/* From a fresh Timer 0 reset (T0 >= 200, then < 64), delay to T0 = s exactly (3-cycle loop, its remainder in nops), store
   the words, delay D (n x 3 + k) and read GPUSTAT. */
#define SYNC_HEAD \
        ".set noreorder\n" \
        "lui $t0, 0x1f80\n" \
        "la $t1, 2f\n" \
        "sll $t2, %[k], 2\n" \
        "subu $t1, $t1, $t2\n" \
        "5:\n" \
        "lhu $t3, 0x1100($t0)\n" \
        "nop\n" \
        "sltiu $t5, $t3, 200\n" \
        "bnez $t5, 5b\n" \
        "nop\n" \
        "6:\n" \
        "lhu $t3, 0x1100($t0)\n" \
        "nop\n" \
        "sltiu $t5, $t3, 64\n" \
        "beqz $t5, 6b\n" \
        "nop\n" \
        "lhu $t3, 0x1100($t0)\n" \
        "nop\n" \
        "subu $t4, %[s], $t3\n" \
        "7:\n" \
        "addiu $t4, $t4, -3\n" \
        "bgtz $t4, 7b\n" \
        "nop\n" \
        "la $t6, 8f\n" \
        "sll $t5, $t4, 2\n" \
        "addiu $t6, $t6, -8\n" \
        "subu $t6, $t6, $t5\n" \
        "jr $t6\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "8:\n"
#define PROBE_TAIL \
        "beqz %[n], 3f\n" \
        "nop\n" \
        "4:\n" \
        "addiu %[n], %[n], -1\n" \
        "bnez %[n], 4b\n" \
        "nop\n" \
        "3:\n" \
        "jr $t1\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "2:\n" \
        "lw %[st], 0x1814($t0)\n" \
        "nop\n" \
        ".set reorder\n"
static uint32_t probe4(const uint32_t* w, uint32_t s, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(SYNC_HEAD
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        PROBE_TAIL
        : [st] "=r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [s] "r"(s), [k] "r"(k)
        : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    return st;
}
#define D2_MADR 0x1F8010A0u
#define D2_BCR  0x1F8010A4u
#define D2_CHCR 0x1F8010A8u
#define DPCR    0x1F8010F0u
static const int NWAY = 10;
static const char* const WAY[NWAY] = { "warm", "cold", "cpu 020B", "dma 020B", "dma 2 nodes", "dma+spr", "dma 008D", "dma / cpu", "cpu / dma", "dma same" };
static const uint32_t HOME = 0xE1000089u;
static uint32_t W[4];
static uint32_t L[32] __attribute__((aligned(16)));
static uint32_t g_off = 1500u;
static int g_way = 0;
static void sync() {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); while (now() - t0 < g_off) {} }
}
static void spr(uint32_t cmd, int x, int y, int u, int v, int w, int h) { write32(GP0, cmd); write32(GP0, xy(x, y)); write32(GP0, 0x3c000000u | ((uint32_t)v << 8) | (uint32_t)u); write32(GP0, xy(w, h)); }
static uint32_t addr(const uint32_t* p) { return (uint32_t)p & 0x00FFFFFFu; }
/* nodes: n[i] words each from w[], chained in L; then the list sent by DMA2 and waited out */
static void list(const uint32_t* w, const int* n, int nodes) {
    uint32_t* p = L;
    for (int i = 0; i < nodes; i++) { uint32_t* nx = p + 1 + n[i]; p[0] = ((uint32_t)n[i] << 24) | (i == nodes - 1 ? 0x00FFFFFFu : addr(nx)); for (int k = 0; k < n[i]; k++) p[1 + k] = *w++; p = nx; }
    write32(GP1, 0x04000002u);
    write32(D2_MADR, addr(L)); write32(D2_BCR, 0); write32(D2_CHCR, 0x01000401u);
    { const uint32_t t0 = now(); while ((read32(D2_CHCR) & 0x01000000u) && now() - t0 < 400000u) {} }
    waitReady();
    write32(GP1, 0x04000000u);
}
static uint32_t once(uint32_t s, uint32_t d) {
    waitReady(); write32(GP0, HOME);
    for (int q = 0; q < 4; q++) write32(GP0, W[q]);   /* the sprite's lines into the cache */
    waitReady();
    static const int N2[1] = { 2 }, N11[2] = { 1, 1 }, N141[3] = { 1, 4, 1 }, N1[1] = { 1 };
    switch (g_way) {
        case 1: spr(0x65808080u, 0, 32, 0, 96 + 32, 48, 16); break;
        case 2: write32(GP0, 0xE100020Bu); write32(GP0, HOME); break;
        case 3: { const uint32_t w[2] = { 0xE100020Bu, HOME }; list(w, N2, 1); } break;
        case 4: { const uint32_t w[2] = { 0xE100020Bu, HOME }; list(w, N11, 2); } break;
        case 5: { const uint32_t w[6] = { 0xE100020Bu, 0x65808080u, xy(64, 32), 0x3c000000u | (224u << 8), xy(16, 16), HOME }; list(w, N141, 3); } break;
        case 6: { const uint32_t w[2] = { 0xE100008Du, HOME }; list(w, N2, 1); } break;
        case 7: { const uint32_t w[1] = { 0xE100020Bu }; list(w, N1, 1); write32(GP0, HOME); } break;
        case 8: { write32(GP0, 0xE100020Bu); const uint32_t w[1] = { HOME }; list(w, N1, 1); } break;
        case 9: { const uint32_t w[1] = { HOME }; list(w, N1, 1); } break;
        default: break;
    }
    sync();
    const uint32_t n = d / 3, k = d - 3 * n;
    return probe4(W, s, n, k);
}
static uint32_t search(uint32_t s, uint32_t lo, uint32_t hi) {
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2;
        if (once(s, mid) & 0x04000000u) hi = mid; else lo = mid + 1;
    }
    return lo;
}

static uint16_t D[NWAY][3];
int main() {
    printf("\ngpu/gpu-tex-flush3\n");
    printf("An 8-bit 48x16 sprite of page 9 cached, GP0(E1h) 020Bh and back by the CPU or by a DMA2 linked list, the sprite timed\n");
    printf("(bit 26's first D, its words stored back to back in the vertical blanking), three times each. No assertions.\n\n");
    const uint32_t stat0 = read32(GP1);
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), m0 = read16(T0_MODE);
    const uint32_t dpcr = read32(DPCR);
    write32(DPCR, dpcr | 0x00000800u);   /* DMA2 enabled */
    write16(T2_MODE, 0);
    write16(T0_MODE, 0x0003);   /* sysclock, sync mode 1: reset at the hblank gate's end */
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000400u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    /* every texel and every CLUT entry one non-zero colour: all pixels drawn, at any depth */
    for (int q = 0; q < 4; q++) { waitReady(); write32(GP0, 0x02305070u); write32(GP0, xy((q & 1) * 512, (q >> 1) * 256)); write32(GP0, xy(512, 256)); }
    waitReady();
    write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (239u << 10) | 319u); write32(GP0, 0xE5000000u);
    write32(GP1, 0x08000001u); write32(GP1, 0x03000000u);   /* 320x240 */
    write32(GP1, 0x05000000u);
    write32(GP1, 0x06000000u | ((0x260u + 2560u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | ((16u + 240u) << 10) | 16u);
    W[0] = 0x65808080u; W[1] = xy(0, 0); W[2] = 0x3c000000u | (96u << 8); W[3] = xy(48, 16);
    for (int y = 0; y < NWAY; y++) for (int r = 0; r < 3; r++) {
        g_way = y;
        once(64, 9000); once(64, 9000);   /* the code warm */
        D[y][r] = (uint16_t)search(64, 0, 4001);
    }
    waitReady();
    write32(GP0, 0xE1000400u); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u); write32(GP0, 0xE5000000u);
    write32(GP0, 0x02000000u); write32(GP0, xy(0, 0)); write32(GP0, xy(1023, 511));
    waitReady();
    write32(GP1, 0x08000000u | ((stat0 >> 17) & 0x3F) | (((stat0 >> 16) & 1) << 6) | (((stat0 >> 14) & 1) << 7));
    write32(GP1, 0x03000000u | ((stat0 >> 23) & 1));
    waitReady();
    write32(DPCR, dpcr);
    write16(T0_MODE, m0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int y = 0; y < NWAY; y++) printf("  %-11s : %u %u %u\n", WAY[y], (unsigned)D[y][0], (unsigned)D[y][1], (unsigned)D[y][2]);
    printf("\ngpu/gpu-tex-flush3: Done.\n");
    for (;;) VSync(0);
}
