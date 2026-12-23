/*
 * hwtests/dma-bus-rows2 - THREE OF dma-bus-rows' RULES ASKED AGAIN IN OTHER SHAPES (2026-12-23, the GPU session, on main's order). No older test has them, and
 * the rows a rule was made from do not check it. Forecast: experiments/gpureach/busrows/FORECAST2.md, committed before a console ran this.
 *
 *   H r o f       BCR r (0, 3, 4; 2 beside them) = 7:32, a clear of o words running (0 none), then as f:
 *                 0 bytes from the top down  1 the low half alone  2 the high half alone  3 one byte (+1)  4 the low half, a word to ANOTHER BCR, the high half
 *                 5 a whole word 9:9, then the low half  6 the high half twice; printed high:low
 *   R a b x       a clear at a bad address a (0 = 800000h, 1 = A00000h, 2 = FFFFF8h, 3 = 10h with b words, so it runs down past 0) of b words, 8 no-ops, then x:
 *                 0 Timer 2, 1 four RAM loads and Timer 2, 2 a chopped upload of 64 words (16 + 16) polled until it is over; Timer 2, Busy, DICR bit 15; a 3: the words
 *                 changed at 0-10h too (they are saved and put back)
 *   L p c k v n   a chopped upload of 256 words (pieces of 2^p, CPU windows of 2^c), k cycles, BCR2 = v (as f says: 0 a word, 1 a low halfword), n cycles: moved, BCR2, Busy
 *
 * The picture is 1,024 words, more than any row can send, so no word reaches GP0 as a command. EVERY WAIT IS BOUNDED; the channels are cleared between rows.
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

static uint32_t bcrReg(int r) { return 0x1084u + 16u * (uint32_t)r; }
static void h(int r, int o, int f) {
    const uint32_t reg = bcrReg(r), other = bcrReg(r == 0 ? 3 : 0);
    printf("H r%d o%d f%d ", r, o, f);
    for (int d = 0; d < ND; d++) {
        if (o) { write32(MADR6, (uint32_t)&ot[o - 1] & 0xFFFFFCu); write32(BCR6, (uint32_t)o); }
        write32(0x1F800000u + reg, 0x00070020u); const uint32_t keep = read32(0x1F800000u + other);
        begin(d, 0x00005634u, 0x11000002u);                          /* a0: 34h, 56h; v0: 0012h; v1: 9:9 */
        li(V0, 0x00000012u); li(V1, 0x00090009u); emit(I(0xD, ZR, T6, 0x56));
        emit(o ? SW(A1, 0x10E8, T0) : 0u); nops(12);
        if (f == 0) { emit(SB(ZR, reg + 3, T0)); emit(SB(V0, reg + 2, T0)); emit(SB(T6, reg + 1, T0)); emit(SB(A0, reg, T0)); }
        else if (f == 1) emit(SH(A0, reg, T0));
        else if (f == 2) emit(SH(V0, reg + 2, T0));
        else if (f == 3) emit(SB(T6, reg + 1, T0));
        else if (f == 4) { emit(SH(A0, reg, T0)); emit(SW(V1, other, T0)); emit(SH(V0, reg + 2, T0)); }
        else if (f == 5) { emit(SW(V1, reg, T0)); emit(SH(A0, reg, T0)); }
        else { emit(SH(T6, reg + 2, T0)); emit(SH(V0, reg + 2, T0)); }
        end(0, 0, 0); go(); waitT2(1500);
        const uint32_t v = read32(0x1F800000u + reg); printf(" %u:%u", (unsigned)(v >> 16), (unsigned)(v & 0xFFFF)); clean(); write32(0x1F800000u + other, keep);
    }
    write32(0x1F800000u + reg, 0); printf("\n");
}
static void r(int a, int b, int x) {
    static const uint32_t AD[4] = { 0x00800000u, 0x00A00000u, 0x00FFFFF8u, 0x00000010u };
    volatile uint32_t* const low = (volatile uint32_t*)0xA0000000u; uint32_t save[8];
    printf("R a%d b%d x%d ", a, b, x);
    for (int d = 0; d < ND; d++) {
        for (int i = 0; i < 8; i++) save[i] = low[i];
        if (x == 2) upload(64, 32, 64);
        write32(MADR6, AD[a]); write32(BCR6, (uint32_t)b);
        begin(d, 0x11000101u | (4u << 16) | (4u << 20), 0x11000002u);
        emit(SW(A1, 0x10E8, T0)); nops(8);
        if (x == 1) access(4);
        if (x == 2) {
            emit(SW(A0, 0x10A8, T0)); emit(ADDIU(V0, ZR, 2000)); const int top = n;
            emit(LW(T6, 0x10A8, T0)); emit(0); emit(AND(AT, T6, T1)); emit(BEQ(AT, ZR, 4)); emit(ADDIU(V0, V0, -1)); emit(BNE(V0, ZR, top - (n + 1))); emit(0); emit(0);
        }
        end(0x10E8, 0, 0);
        const uint16_t t = go(); waitT2(2000); int ch = 0;
        for (int i = 0; i < 8; i++) { if (low[i] != save[i]) ch++; low[i] = save[i]; }
        printf(" %u/%u/%u/%d", (unsigned)t, (unsigned)((out[2] >> 24) & 1), (unsigned)((read32(DICR) >> 15) & 1), ch); clean();
    }
    printf("\n");
}
static void l(int p, int c, int k, int v, int f, int cyc) {
    printf("L p%d c%d k%d v%d f%d n%d ", p, c, k, v, f, cyc);
    for (int d = 0; d < ND; d++) {
        upload(64, 32, 256); begin(d, 0x11000101u | ((uint32_t)p << 16) | ((uint32_t)c << 20), (uint32_t)v);
        emit(SW(A0, 0x10A8, T0)); spin(k); emit(v ? (f ? SH(A1, 0x10A4, T0) : SW(A1, 0x10A4, T0)) : 0u); spin(cyc);
        end(0x10A0, 0x10A4, 0x10A8); go();
        printf(" %u/%u:%u/%u", (unsigned)moved(out[2]), (unsigned)(out[3] >> 16), (unsigned)(out[3] & 0xFFFF), (unsigned)((out[4] >> 24) & 1)); clean();
    }
    printf("\n");
}

int main() {
    printf("\ndma/dma-bus-rows2\n");
    printf("DMA2 and DMA6 against the bus, again: H BCR halves behind a clear, R clears at bad addresses, L BCR2 stored in a chopped upload. No asserts.\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR); dicr0 = read32(DICR); write32(DPCR, dpcr0 | 0x08000800u);
    for (int i = 0; i < 1024; i++) buf[i] = (uint32_t)(i + 1);          /* plain picture data; the picture takes all 1,024 */
    clean();
    { static const int RG[4] = { 0, 3, 4, 2 }; for (int i = 0; i < 4; i++) for (int f = 0; f < 7; f++) { if (i == 0) h(RG[i], 0, f); h(RG[i], i & 1 ? 64 : 300, f); } }
    for (int a = 0; a < 3; a++) for (int x = 0; x < 3; x++) { r(a, 200, x); if (!x) r(a, 2000, x); }
    r(3, 5, 0); r(3, 16, 0); r(3, 16, 1);
    l(4, 6, 0, 0, 0, 8000); l(4, 6, 1200, 64, 0, 8000); l(4, 6, 1280, 40, 0, 8000); l(4, 6, 1300, 40, 0, 8000); l(4, 6, 1320, 40, 0, 8000); l(4, 6, 600, 512, 0, 8000); l(4, 6, 300, 1, 0, 8000); l(4, 6, 300, 100, 0, 8000); l(4, 6, 300, 100, 1, 8000);
    l(3, 5, 200, 24, 0, 8000); l(3, 5, 200, 300, 0, 600); l(2, 7, 700, 3, 0, 8000); l(4, 6, 3000, 50, 0, 1000);
    write32(DICR, dicr0 & 0x00FF7FFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2); write32(I_STAT, ~8u);
    ExitCriticalSection();
    printf("\ndma/dma-bus-rows2: Done.\n");
    for (;;) VSync(0);
}
