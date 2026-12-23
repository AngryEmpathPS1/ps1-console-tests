/*
 * hwtests/dma-bus-rows - DMA2 AND DMA6 AGAINST THE BUS: SEVEN QUESTIONS FROM THE READ-THROUGH (2026-12-23, the GPU session).
 * experiments/readthrough/F.md and G.md found what this core does by reading it; no console had been asked. Only rows where the core
 * and the other answer print different numbers, plus the few they are compared with. Forecast: experiments/gpureach/busrows/FORECAST.md.
 *
 *   G1 w k a    a chopped upload (16-word pieces, CPU window 2^w cycles), k no-ops behind CHCR2's store, a = RAM loads; Timer 2
 *   G3 k a      an unchopped SyncMode 0 upload of 200 words, k no-ops, a RAM loads; Timer 2
 *   G4 s n      a VRAM read of n words by SyncMode s (1 = 16-word blocks): time until Busy is seen clear; right words, first wrong, its value
 *   F1 o n      a 64-block SyncMode 1 upload, 20 no-ops, a clear of o words (0 none), n cycles of cached loop; words moved (MADR2); Timer 2
 *   F7 r o f    BCR r (2 / 6) = 7:32, then its halves 1:64 stored as f (0 low first, 1 high first, 2 four bytes), o = behind a 400-word clear
 *   F3 v n      a chopped 256-word upload (16 + 64), BCR2 = v stored on the way (0 none), n cycles later: words moved, BCR2, Busy
 *   F2 m b a    a clear at FFFFFCh (m 1, refused) or in RAM (m 0) of b words (0 = 65,536, m 1 only), 8 no-ops, then a: 0 nothing,
 *               1 a RAM load, 2 a call into a cold line; Timer 2 (mod 65,536), Busy right behind it, DICR bit 15 afterwards
 *
 * Every block runs first with its I/O base on a piece of RAM, so its lines are cached when it counts (the called line is thrown out again
 * in front of each pass). Four rows of numbers: 0, 16, 32, 48 more no-ops in front, against the refresh. EVERY WAIT IS BOUNDED, and the
 * channels, the GPU's command buffer and DICR are cleared between rows: some of these may leave a channel busy for good.
 */
#include <common.h>
#include <psxapi.h>
#include <psxgpu.h>
#include <stdint.h>
#include <stdio.h>
#include <io.h>

#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define T2_COUNT 0x1F801120u
#define T2_MODE 0x1F801124u
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define I_STAT 0x1F801070u
#define MADR2 0x1F8010A0u
#define BCR2 0x1F8010A4u
#define CHCR2 0x1F8010A8u
#define MADR6 0x1F8010E0u
#define BCR6 0x1F8010E4u
#define CHCR6 0x1F8010E8u
#define NBUF 8192
#define PAT 0xA5A5A5A5u
#define COLD 0x300            /* word index of the called line; 1,024 words on, its cache twin */
#define ND 4

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t code[2048] __attribute__((aligned(4096)));
static uint32_t buf[NBUF] __attribute__((aligned(4096)));      /* the uploads' source, zeros (GP0 no-ops) past the pattern */
static uint32_t dst[512] __attribute__((aligned(4096)));
static uint32_t ot[1024] __attribute__((aligned(4096)));
static uint32_t shamIo[0x500] __attribute__((aligned(4096)));  /* the first pass's "registers" */
static uint32_t data[64] __attribute__((aligned(4096)));
static volatile uint32_t out[8];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
enum { ZR = 0, AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, T8 = 24, T9 = 25, RA = 31 };
#define SB(rt, off, rs) I(0x28, rs, rt, off)
#define SH(rt, off, rs) I(0x29, rs, rt, off)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define BEQ(rs, rt, off) I(4, rs, rt, off)
#define BNE(rs, rt, off) I(5, rs, rt, off)
#define AND(rd, rs, rt) (((rs) << 21) | ((rt) << 16) | ((rd) << 11) | 0x24)
#define ADDU(rd, rs, rt) (((rs) << 21) | ((rt) << 16) | ((rd) << 11) | 0x21)
#define JR(rs) (((rs) << 21) | 8)
#define JALR(rs) (((rs) << 21) | (31 << 11) | 9)

static int n, bodyAt;
static void emit(uint32_t w) { code[n++] = w; }
static void li(int r, uint32_t v) { emit(I(0xF, 0, r, v >> 16)); emit(I(0xD, r, r, v & 0xFFFF)); }
static void nops(int k) { while (k-- > 0) emit(0); }
static void spin(int cycles) { emit(ADDIU(V0, ZR, cycles / 2)); emit(BNE(V0, ZR, -1)); emit(ADDIU(V0, V0, -1)); }
static void begin(int d, uint32_t a0, uint32_t a1) {   /* a0 / a1: the values the body stores; t0 the I/O base, given by each pass */
    n = 0;
    for (int k = 0; k < 2; k++) { code[COLD + 1024 * k] = JR(T8); code[COLD + 1 + 1024 * k] = 0; code[COLD + 2 + 1024 * k] = 0; code[COLD + 3 + 1024 * k] = 0; }
    emit(ADDU(T9, RA, ZR));
    li(T3, (uint32_t)out); li(A2, (uint32_t)data); li(T1, 0x01000000u); li(A0, a0); li(A1, a1);
    li(T0, (uint32_t)shamIo);
    const int c1 = n; emit(0); emit(0);                /* bal body */
    li(T0, 0x1F800000u);
    const int c2 = n; emit(0); emit(0);
    emit(JR(T9)); emit(0);
    while (n & 3) emit(0);
    bodyAt = n;
    code[c1] = (1u << 26) | (17u << 16) | (uint32_t)((bodyAt - (c1 + 1)) & 0xFFFF);
    code[c2] = (1u << 26) | (17u << 16) | (uint32_t)((bodyAt - (c2 + 1)) & 0xFFFF);
    emit(ADDU(T7, RA, ZR));
    li(AT, (uint32_t)&code[COLD + 1024]); li(A3, (uint32_t)&code[COLD]);
    const int back = n; li(T8, 0); emit(JR(AT)); emit(0);     /* the twin throws the called line out */
    const uint32_t ret = (uint32_t)&code[n]; code[back] = I(0xF, 0, T8, ret >> 16); code[back + 1] = I(0xD, T8, T8, ret & 0xFFFF);
    nops(40 + 16 * d);
    emit(LHU(T5, 0x1120, T0));
}
static void access(int a) {
    if (a == -2) { const int at = n; emit(0); emit(0); emit(JR(A3)); emit(0); const uint32_t r = (uint32_t)&code[n]; code[at] = I(0xF, 0, T8, r >> 16); code[at + 1] = I(0xD, T8, T8, r & 0xFFFF); }
    else for (int i = 0; i < a; i++) emit(LW(V1, 4 * i, A2));
}
static void end(int o1, int o2, int o3) {   /* Timer 2, then up to three registers (offsets from 1F800000h) */
    emit(LHU(T4, 0x1120, T0));
    if (o1) emit(LW(V1, o1, T0));
    if (o2) emit(LW(T6, o2, T0));
    if (o3) emit(LW(V0, o3, T0));
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T4, 4, T3)); emit(SW(V1, 8, T3)); emit(SW(T6, 12, T3)); emit(SW(V0, 16, T3));
    emit(JR(T7)); emit(0);
}
static uint16_t go() { ip_flush(); ((void (*)(void))code)(); return (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]); }

static uint32_t dicr0;
static void waitT2(uint32_t k) { const uint16_t s = read16(T2_COUNT); for (int i = 0; i < 100000 && (uint16_t)(read16(T2_COUNT) - s) < k; i++) {} }
static void gpuIdle() { for (int i = 0; i < 200000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void clean() {
    for (int i = 0; i < 2000 && ((read32(CHCR2) | read32(CHCR6)) & 0x01000000u); i++) {}
    write32(CHCR2, 0); write32(CHCR6, 0); waitT2(3000);
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    for (int i = 0; i < 2048 && (read32(GP1) & (1u << 27)); i++) (void)read32(GP0);
    write32(DICR, dicr0 & 0x00FF7FFFu); gpuIdle();
}
static void image(uint32_t cmd, uint32_t w, uint32_t h) { write32(GP0, cmd); write32(GP0, 256u << 16); write32(GP0, (h << 16) | w); }
static void upload(uint32_t w, uint32_t h, uint32_t bcr) {
    gpuIdle(); write32(GP1, 0x01000000u); write32(GP1, 0x04000002u); image(0xA0000000u, w, h); waitT2(2000);
    write32(MADR2, (uint32_t)buf & 0xFFFFFCu); write32(BCR2, bcr);
}
static uint32_t moved(uint32_t madr) { return ((madr & 0xFFFFFCu) - ((uint32_t)buf & 0xFFFFFCu)) >> 2; }

static void g1(int w, int k, int a) {
    printf("G1 w%d k%d a%d ", w, k, a);
    for (int d = 0; d < ND; d++) {
        upload(64, 8, 256); begin(d, 0x11000101u | (4u << 16) | ((uint32_t)w << 20), 0);
        emit(SW(A0, 0x10A8, T0)); nops(k); access(a); end(0, 0, 0);
        printf(" %u", (unsigned)go()); clean();
    }
    printf("\n");
}
static void g3(int k, int a) {
    printf("G3 k%d a%d ", k, a);
    for (int d = 0; d < ND; d++) {
        upload(100, 4, 200); begin(d, 0x11000001u, 0);
        emit(SW(A0, 0x10A8, T0)); nops(k); access(a); end(0, 0, 0);
        printf(" %u", (unsigned)go()); clean();
    }
    printf("\n");
}
static void g4(int s, int words) {
    const uint32_t w = words == 16 ? 32 : 64, h = (uint32_t)words * 2 / w;
    printf("G4 s%d n%d ", s, words);
    for (int d = 0; d < ND; d++) {
        gpuIdle(); write32(GP1, 0x01000000u); image(0xA0000000u, w, h); for (int i = 0; i < words; i++) write32(GP0, buf[i]);
        gpuIdle(); for (int i = 0; i < 512; i++) dst[i] = PAT;
        write32(GP1, 0x04000003u); image(0xC0000000u, w, h);
        for (int i = 0; i < 100000 && !(read32(GP1) & (1u << 27)); i++) {}
        waitT2(2000); write32(MADR2, (uint32_t)dst & 0xFFFFFCu); write32(BCR2, s ? (((uint32_t)words / 16) << 16) | 16u : (uint32_t)words);
        begin(d, s ? 0x01000200u : 0x11000000u, 0);
        emit(SW(A0, 0x10A8, T0)); emit(ADDIU(V0, ZR, 2000));
        const int top = n;
        emit(LW(T6, 0x10A8, T0)); emit(0); emit(AND(AT, T6, T1)); emit(BEQ(AT, ZR, 4)); emit(ADDIU(V0, V0, -1)); emit(BNE(V0, ZR, top - (n + 1))); emit(0); emit(0);
        end(0, 0, 0);
        const uint16_t t = go(); int right = 0, bad = -1;
        for (int i = 0; i < words; i++) { if (dst[i] == buf[i]) right++; else if (bad < 0) bad = i; }
        printf(" %u/%d/%d/%u", (unsigned)t, right, bad, bad < 0 ? 0u : (unsigned)(dst[bad] & 0xFFFF)); clean();
    }
    printf("\n");
}
static void f1(int o, int cyc) {
    printf("F1 o%d n%d ", o, cyc);
    for (int d = 0; d < ND; d++) {
        upload(64, 32, (64u << 16) | 16u);
        if (o) { write32(MADR6, (uint32_t)&ot[o - 1] & 0xFFFFFCu); write32(BCR6, (uint32_t)o); }
        begin(d, 0x01000201u, 0x11000002u);
        emit(SW(A0, 0x10A8, T0)); nops(20); emit(o ? SW(A1, 0x10E8, T0) : 0u); spin(cyc);
        emit(LW(V1, 0x10A0, T0)); end(0, 0, 0);
        const uint16_t t = go(); printf(" %u/%u", (unsigned)moved(out[2]), (unsigned)t); clean();
    }
    printf("\n");
}
static void f7(int r, int o, int f) {
    const uint32_t reg = r == 2 ? 0x10A4u : 0x10E4u;
    printf("F7 r%d o%d f%d ", r, o, f);
    for (int d = 0; d < ND; d++) {
        write32(MADR6, (uint32_t)&ot[399] & 0xFFFFFCu); write32(BCR6, 400); 
        if (r == 2) write32(BCR2, 0x00070020u); else if (!o) write32(BCR6, 0x00070020u);
        begin(d, 0x00000040u, 0x11000002u);
        emit(ADDIU(V0, ZR, 1)); emit(o ? SW(A1, 0x10E8, T0) : 0u); nops(12);
        if (f == 0) { emit(SH(A0, reg, T0)); emit(SH(V0, reg + 2, T0)); }
        else if (f == 1) { emit(SH(V0, reg + 2, T0)); emit(SH(A0, reg, T0)); }
        else { emit(SB(A0, reg, T0)); emit(SB(ZR, reg + 1, T0)); emit(SB(V0, reg + 2, T0)); emit(SB(ZR, reg + 3, T0)); }
        end(0, 0, 0); go(); waitT2(1500);
        const uint32_t v = read32(0x1F800000u + reg); printf(" %u:%u", (unsigned)(v >> 16), (unsigned)(v & 0xFFFF)); clean();
    }
    printf("\n");
}
static void f3(int v, int cyc) {
    printf("F3 v%d n%d ", v, cyc);
    for (int d = 0; d < ND; d++) {
        upload(64, 8, 256); begin(d, 0x11000101u | (4u << 16) | (6u << 20), (uint32_t)v);
        emit(SW(A0, 0x10A8, T0)); nops(100); emit(v ? SW(A1, 0x10A4, T0) : 0u); spin(cyc);
        end(0x10A0, 0x10A4, 0x10A8); go();
        printf(" %u/%u:%u/%u", (unsigned)moved(out[2]), (unsigned)(out[3] >> 16), (unsigned)(out[3] & 0xFFFF), (unsigned)((out[4] >> 24) & 1)); clean();
    }
    printf("\n");
}
static void f2(int m, int b, int a) {
    printf("F2 m%d b%d a%d ", m, b, a);
    for (int d = 0; d < ND; d++) {
        write32(MADR6, m ? 0x00FFFFFCu : (uint32_t)&ot[b - 1] & 0xFFFFFCu); write32(BCR6, (uint32_t)b);
        begin(d, 0, 0x11000002u);
        emit(SW(A1, 0x10E8, T0)); nops(8); access(a == 2 ? -2 : a); end(0x10E8, 0, 0);
        const uint16_t t = go(); waitT2(2000);
        printf(" %u/%u/%u", (unsigned)t, (unsigned)((out[2] >> 24) & 1), (unsigned)((read32(DICR) >> 15) & 1)); clean();
    }
    printf("\n");
}

int main() {
    printf("\ndma/dma-bus-rows\n");
    printf("DMA2 and DMA6 against the bus: G1 / G3 loads beside chopped / unchopped uploads, G4 VRAM reads, F1 blocks beside a clear, F7 BCR halves, F3 BCR2 stored in flight, F2 a refused clear. No asserts.\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR); dicr0 = read32(DICR); write32(DPCR, dpcr0 | 0x08000800u);
    for (int i = 0; i < 1024; i++) buf[i] = (uint32_t)(i + 1) | ((uint32_t)(i + 1) << 16);
    clean();
    /* k 6: in front of the first piece; the others inside its CPU window (it ends at 26) */
    g1(7, 6, 0); g1(7, 6, 1);
    { static const int W[7] = { 7, 7, 7, 6, 6, 4, 4 }, K[7] = { 28, 60, 110, 28, 60, 26, 30 }; for (int i = 0; i < 7; i++) { g1(W[i], K[i], 0); g1(W[i], K[i], 1); } }
    { static const int K[3] = { 6, 16, 36 }; for (int i = 0; i < 3; i++) { g3(K[i], 0); g3(K[i], 2); g3(K[i], 4); } }
    g4(0, 16); g4(0, 64); g4(0, 512); g4(1, 64); g4(1, 512);
    { static const int O[3] = { 0, 100, 400 }, N[3] = { 500, 800, 1200 }; for (int o = 0; o < 3; o++) for (int i = 0; i < 3; i++) f1(O[o], N[i]); }
    for (int r = 2; r <= 6; r += 4) for (int o = 0; o < 2; o++) for (int f = 0; f < 3; f++) f7(r, o, f);
    { static const int V[4] = { 0, 16, 64, 128 }; for (int v = 0; v < 4; v++) { f3(V[v], 600); f3(V[v], 5000); } }
    for (int a = 0; a < 3; a++) { f2(0, 100, a); f2(1, 100, a); f2(1, 1000, a); f2(1, 0, a); }
    write32(DICR, dicr0 & 0x00FF7FFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2); write32(I_STAT, ~8u);
    ExitCriticalSection();
    printf("\ndma/dma-bus-rows: Done.\n");
    for (;;) VSync(0);
}
