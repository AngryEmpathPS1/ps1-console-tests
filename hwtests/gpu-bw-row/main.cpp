/*
 * gpu/gpu-bw-row - ps1-tests gpu/bandwidth's ROW OF 400 PRIMITIVES BY ITS DrawPrim's OWN STEPS, TIMER 1 COUNTING HBLANKS AS THE TEST
 * DOES AND TIMER 2 READ AT EVERY PRIMITIVE'S END; INTERRUPTS OFF AND ON (the GPU session, 2026-11-30)
 *
 * WHY. gpu/bandwidth's "Rectangle textured" row reads 15,121 .. 15,126 hblanks on the consoles and 15,083 on v0.377.388: 0.25%,
 * one sprite's time in 400. On five consoles today the sprite is this core's to 1-3 cycles from 34 start points around the
 * frame (hwtests/gpu-spr-frame), 12-25 cycles more in DrawPrim's sequence of four (hwtests/gpu-bw-row), and GPUSTAT's bit
 * 28, reads of GPUSTAT and GP1(04h) are as here. What is left is the row itself: 400 of them, 58 frames, interrupts on.
 *
 * WHAT IT DOES. The display 320 x 240, the 4-bit 320 x 240 sprite that draws nothing (and the flat rectangle). A row: Timer 1
 * to hblanks (its mode stored: the count from 0), then 400 times DrawPrim's steps - wait for bit 28, ~350 cycles, GP1(04h) = 0,
 * the words - Timer 2 read each time bit 28 comes back (the end of the primitive before), Timer 1 read when it comes back for
 * the 400th (where the test reads it), and Timer 2 at bit 26. Rows: the sprite with interrupts off, the sprite with them on
 * (ExitCriticalSection: this program's VBlank handler runs), the flat rectangle with them off.
 *
 * READ IT LIKE THIS. Per row: the hblanks, I_MASK, the 399 full periods' sum (Timer 2, each taken as 65,536 + its 16 bits),
 * their smallest and largest, and all 400 marks' differences less 65,536 (the first is the first primitive's own wait, the
 * last the 400th to bit 26). A sprite is 79,200 .. 81,984 by where in the frame it starts. If the hblanks are the consoles'
 * 15,12x with interrupts off, the marks say which primitives are long; if only with them on, it is the interrupts.
 * No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-bw-row.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
/* hwtests/gpu-bw-fill is this file with BW_FILL: its first shape, and so its two rows with interrupts off and on, is the fill
 * 320 x 240 (02h), three words as the flat rectangle's. */
#ifndef TEST_NAME
#define TEST_NAME "gpu/gpu-bw-row"
#endif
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
static uint32_t uv(int u, int v, uint32_t hi) { return (hi << 16) | ((uint32_t)(v & 0xFF) << 8) | (uint32_t)(u & 0xFF); }
static uint32_t tpage(int depth) { return (8u + 2u * (uint32_t)depth) | (1u << 4) | ((uint32_t)depth << 7); }   /* 4-bit X 512, 8-bit X 640, 15-bit X 768; Y 256 */
static uint32_t clutOf(int depth) { return (uint32_t)(480 + depth) << 6; }                             /* (0,480) / (0,481) */

/* THE LOCK: Timer 0 (cycles since hblank's reset) read once; d = phase - count, a line (2,153) more if that is negative (no branch); then
 * d cycles to the cycle - d / 4 turns of a 4-cycle loop and d & 3 single cycles through a sled. Registers only. */
#define LOCK \
        ".set noreorder\n" \
        "lui $t0, 0x1f80\n" \
        "lhu $t3, 0x1100($t0)\n" \
        "nop\n" \
        "subu $t3, %[phi], $t3\n" \
        "sra $t4, $t3, 31\n" \
        "andi $t4, $t4, 2153\n" \
        "addu $t3, $t3, $t4\n" \
        "andi $t5, $t3, 3\n" \
        "srl $t3, $t3, 2\n" \
        "la $t6, 6f\n" \
        "sll $t5, $t5, 2\n" \
        "subu $t6, $t6, $t5\n" \
        "beqz $t3, 5f\n" \
        "nop\n" \
        "7:\n" \
        "addiu $t3, $t3, -1\n" \
        "nop\n" \
        "bnez $t3, 7b\n" \
        "nop\n" \
        "5:\n" \
        "jr $t6\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "6:\n"
#undef REPS
#define REPS ""
/* the sprite's four words at the locked start, then 3 n + k cycles and one GPUSTAT read */
static uint32_t probe4x1(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "la $t1, 2f\n"
        "sll $t2, %[k], 2\n"
        "subu $t1, $t1, $t2\n"
        LOCK
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        REPS
        "beqz %[n], 3f\n"
        "nop\n"
        "4:\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "3:\n"
        "jr $t1\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "2:\n"
        "lw %[st], 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [st] "=&r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    return st;
}
#undef REPS
#define REPS  "sw %[w0], 0x1810($t0)\n"  "sw %[w1], 0x1810($t0)\n"  "sw %[w2], 0x1810($t0)\n"  "sw %[w3], 0x1810($t0)\n"
/* the sprite's four words at the locked start, then 3 n + k cycles and one GPUSTAT read */
static uint32_t probe4x2(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "la $t1, 2f\n"
        "sll $t2, %[k], 2\n"
        "subu $t1, $t1, $t2\n"
        LOCK
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        REPS
        "beqz %[n], 3f\n"
        "nop\n"
        "4:\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "3:\n"
        "jr $t1\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "2:\n"
        "lw %[st], 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [st] "=&r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    return st;
}
#undef REPS
#define REPS  "sw %[w0], 0x1810($t0)\n"  "sw %[w1], 0x1810($t0)\n"  "sw %[w2], 0x1810($t0)\n"  "sw %[w3], 0x1810($t0)\n"  "sw %[w0], 0x1810($t0)\n"  "sw %[w1], 0x1810($t0)\n"  "sw %[w2], 0x1810($t0)\n"  "sw %[w3], 0x1810($t0)\n"
/* the sprite's four words at the locked start, then 3 n + k cycles and one GPUSTAT read */
static uint32_t probe4x3(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k) {
    uint32_t st;
    __asm__ volatile(
        ".set noreorder\n"
        "la $t1, 2f\n"
        "sll $t2, %[k], 2\n"
        "subu $t1, $t1, $t2\n"
        LOCK
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        REPS
        "beqz %[n], 3f\n"
        "nop\n"
        "4:\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "3:\n"
        "jr $t1\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "nop\n"
        "2:\n"
        "lw %[st], 0x1814($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [st] "=&r"(st), [n] "+r"(n) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [k] "r"(k), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    return st;
}
static uint32_t probe4(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k, int reps) { return reps == 3 ? probe4x3(w, phi, n, k) : reps == 2 ? probe4x2(w, phi, n, k) : probe4x1(w, phi, n, k); }
static uint32_t timeIdle(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t* polls) {
    uint32_t c0, c1, p = 0;
    __asm__ volatile(
        ".set noreorder\n"
        LOCK
        "lhu %[c0], 0x1120($t0)\n"
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        "beqz %[n], 3f\n"
        "nop\n"
        "4:\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "3:\n"
        "lui $t2, 0x0400\n"
        "5:\n"
        "lw $t1, 0x1814($t0)\n"
        "addiu %[p], %[p], 1\n"
        "and $t1, $t1, $t2\n"
        "beqz $t1, 5b\n"
        "nop\n"
        "lhu %[c1], 0x1120($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [c0] "=&r"(c0), [c1] "=&r"(c1), [n] "+r"(n), [p] "+r"(p) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    *polls = p;
    return (c1 - c0) & 0xFFFFu;
}
static uint32_t timeIstat(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t* polls) {
    uint32_t c0, c1, p = 0;
    __asm__ volatile(
        ".set noreorder\n"
        LOCK
        "lhu %[c0], 0x1120($t0)\n"
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        "beqz %[n], 3f\n"
        "nop\n"
        "4:\n"
        "lw $t1, 0x1070($t0)\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "3:\n"
        "lui $t2, 0x0400\n"
        "5:\n"
        "lw $t1, 0x1814($t0)\n"
        "addiu %[p], %[p], 1\n"
        "and $t1, $t1, $t2\n"
        "beqz $t1, 5b\n"
        "nop\n"
        "lhu %[c1], 0x1120($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [c0] "=&r"(c0), [c1] "=&r"(c1), [n] "+r"(n), [p] "+r"(p) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    *polls = p;
    return (c1 - c0) & 0xFFFFu;
}
static uint32_t timeStat(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t* polls) {
    uint32_t c0, c1, p = 0;
    __asm__ volatile(
        ".set noreorder\n"
        LOCK
        "lhu %[c0], 0x1120($t0)\n"
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        "beqz %[n], 3f\n"
        "nop\n"
        "4:\n"
        "lw $t1, 0x1814($t0)\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "3:\n"
        "lui $t2, 0x0400\n"
        "5:\n"
        "lw $t1, 0x1814($t0)\n"
        "addiu %[p], %[p], 1\n"
        "and $t1, $t1, $t2\n"
        "beqz $t1, 5b\n"
        "nop\n"
        "lhu %[c1], 0x1120($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [c0] "=&r"(c0), [c1] "=&r"(c1), [n] "+r"(n), [p] "+r"(p) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    *polls = p;
    return (c1 - c0) & 0xFFFFu;
}
static uint32_t timeGp1(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t* polls) {
    uint32_t c0, c1, p = 0;
    __asm__ volatile(
        ".set noreorder\n"
        LOCK
        "lhu %[c0], 0x1120($t0)\n"
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        "lui $t1, 0x0400\n"
        "sw $t1, 0x1814($t0)\n"
        "beqz %[n], 3f\n"
        "nop\n"
        "4:\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "3:\n"
        "lui $t2, 0x0400\n"
        "5:\n"
        "lw $t1, 0x1814($t0)\n"
        "addiu %[p], %[p], 1\n"
        "and $t1, $t1, $t2\n"
        "beqz $t1, 5b\n"
        "nop\n"
        "lhu %[c1], 0x1120($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [c0] "=&r"(c0), [c1] "=&r"(c1), [n] "+r"(n), [p] "+r"(p) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [phi] "r"(phi) : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory");
    *polls = p;
    return (c1 - c0) & 0xFFFFu;
}
static uint32_t loopIdle(uint32_t n) {
    uint32_t c0, c1;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lhu %[c0], 0x1120($t0)\n"
        "nop\n"
        "4:\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "lhu %[c1], 0x1120($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [c0] "=&r"(c0), [c1] "=&r"(c1), [n] "+r"(n) : : "t0", "t1", "memory");
    return (c1 - c0) & 0xFFFFu;
}
static uint32_t loopIstat(uint32_t n) {
    uint32_t c0, c1;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lhu %[c0], 0x1120($t0)\n"
        "nop\n"
        "4:\n"
        "lw $t1, 0x1070($t0)\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "lhu %[c1], 0x1120($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [c0] "=&r"(c0), [c1] "=&r"(c1), [n] "+r"(n) : : "t0", "t1", "memory");
    return (c1 - c0) & 0xFFFFu;
}
static uint32_t loopStat(uint32_t n) {
    uint32_t c0, c1;
    __asm__ volatile(
        ".set noreorder\n"
        "lui $t0, 0x1f80\n"
        "lhu %[c0], 0x1120($t0)\n"
        "nop\n"
        "4:\n"
        "lw $t1, 0x1814($t0)\n"
        "addiu %[n], %[n], -1\n"
        "bnez %[n], 4b\n"
        "nop\n"
        "lhu %[c1], 0x1120($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [c0] "=&r"(c0), [c1] "=&r"(c1), [n] "+r"(n) : : "t0", "t1", "memory");
    return (c1 - c0) & 0xFFFFu;
}
/* the first primitive's words at the locked start; Timer 2 read before them */
static uint32_t startA(const uint32_t* w, uint32_t phi) {
    uint32_t c0;
    __asm__ volatile(
        ".set noreorder\n"
        LOCK
        "lhu %[c0], 0x1120($t0)\n"
        "sw %[w0], 0x1810($t0)\n"
        "sw %[w1], 0x1810($t0)\n"
        "sw %[w2], 0x1810($t0)\n"
        "sw %[w3], 0x1810($t0)\n"
        ".set reorder\n"
        : [c0] "=&r"(c0) : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [phi] "r"(phi) : "t0", "t3", "t4", "t5", "t6", "memory");
    return c0;
}
/* the lock alone: Timer 0 read again where the first word would be stored */
static uint32_t lockRead(uint32_t phi) {
    uint32_t c;
    __asm__ volatile(
        LOCK
        "lhu %[c], 0x1100($t0)\n"
        "nop\n"
        ".set reorder\n"
        : [c] "=&r"(c) : [phi] "r"(phi) : "t0", "t3", "t4", "t5", "t6", "memory");
    return c;
}

/* a row of the table: a W x H sprite (cmd 64h or 66h), every texel drawn or none; the CLUT warm or cold; on shown lines or in the blanking */
struct Shape { char name[44]; uint8_t depth, h, warm, blank, at0, reps; uint16_t w, a, b; uint32_t wd[4], pre[4]; };
#define MAXS 48
#define NJ 1
static Shape S[MAXS];
static int NS = 0;
static int gBlank = 0;
static void spr(uint32_t c, int depth, int w, int h, int drawn, int warm, int reps, int at0 = 0) {
    const int blank = gBlank;
    if (NS >= MAXS) return;
    Shape& s = S[NS++]; s.depth = (uint8_t)depth; s.w = (uint16_t)w; s.h = (uint8_t)h; s.a = 0; s.b = (uint16_t)(drawn ? w : 0); s.warm = (uint8_t)warm; s.blank = (uint8_t)blank; s.at0 = (uint8_t)at0; s.reps = (uint8_t)reps;
    sprintf(s.name, "%d %02x %3dx%-3d %s x%d %s", depth == 3 ? 0 : depth == 2 ? 15 : depth ? 8 : 4, (unsigned)c, w, h, drawn ? "all" : "none", reps, reps == 1 ? "pause+gp1" : reps == 2 ? "gp1" : "plain");
    if (depth == 3) { s.wd[0] = 0x00000000u; s.wd[1] = 0x60808080u; s.wd[2] = xy(0, 0); s.wd[3] = ((uint32_t)h << 16) | (uint32_t)w; s.pre[0] = 0; return; }   /* the flat rectangle: a GP0(00h) word first, four words as the sprite */
    s.wd[0] = (c << 24) | 0x808080u; s.wd[1] = at0 ? xy(0, 0) : xy(0, 128); s.wd[2] = uv(0, 0, clutOf(depth)); s.wd[3] = ((uint32_t)h << 16) | (uint32_t)w;
    s.pre[0] = 0x64808080u; s.pre[1] = xy(600, 100); s.pre[2] = uv(0, 40, clutOf(depth)); s.pre[3] = (1u << 16) | 1u;   /* the same CLUT, a texel 40 lines down: index 0, not drawn */
}
static void three(int depth, int w, int h, int warm, int blank) { spr(0x64, depth, w, h, 0, warm, blank); spr(0x64, depth, w, h, 1, warm, blank); spr(0x66, depth, w, h, 1, warm, blank); }
static void defs() {
#ifdef BW_FILL
    spr(0x02, 3, 320, 240, 1, 0, 1); S[0].wd[1] = 0x02000000u;
#else
    spr(0x64, 0, 320, 240, 0, 1, 1, 1);
#endif
    spr(0x60, 3, 320, 240, 1, 0, 1);
}

/* the shape's texture at its depth's slot (u 0, v 0): index 1 where drawn, 0 elsewhere (by the CPU, the GPU idle around it) */
static void texture(const Shape& s) {
    const int per = s.depth == 2 ? 1 : s.depth ? 2 : 4, wHalf = (s.w + per - 1) / per, x = 512 + 128 * s.depth, y = 256;
    waitReady();
    write32(GP0, 0xA0000000u); write32(GP0, xy(x, y)); write32(GP0, ((uint32_t)s.h << 16) | (uint32_t)wHalf);
    uint32_t word = 0; int half = 0;
    for (int r = 0; r < s.h; r++) for (int k = 0; k < wHalf; k++) {
        uint32_t h = 0;
        for (int t = 0; t < per; t++) if (k * per + t >= s.a && k * per + t < s.b) h |= 1u << (t * (16 / per));
        if (half) { write32(GP0, word | (h << 16)); half = 0; } else { word = h; half = 1; }
    }
    if (half) write32(GP0, word);
    waitReady();
}

/* before a probe: GP0(01h), the caches empty - and for a warm row the 1 x 1 sprite that loads the CLUT, done before the probe */
static void prime(const Shape& s) {
    waitReady();
    write32(GP0, 0x01000000u);
    waitReady();
    if (s.warm && s.pre[0]) { write32(GP0, s.pre[0]); write32(GP0, s.pre[1]); write32(GP0, s.pre[2]); write32(GP0, s.pre[3]); waitReady(); }
}
static void sync(int blank) {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); const uint32_t w = blank == 2 ? 500000u : blank ? 20000u : 80000u; while (now() - t0 < w) {} }
}
#define KP 4
static uint32_t mk[MAXS][2][KP + 1];
/* DrawPrim's sequence KP - 1 times behind the first: m[j] = Timer 2 (from the first word) when bit 28 comes back for the j-th time
 * (m[0] behind the first one's words, m[j] the end of primitive j), m[KP] at bit 26 */
static void stream(const Shape& s, int mode, uint32_t* m) {
    const int flat = s.depth == 3;
    prime(s); sync(s.blank);
    const uint32_t c0 = startA(s.wd, 0);
    for (int j = 1; j < KP; j++) {
        while (!(read32(GP1) & 0x10000000u)) {}
        m[j - 1] = (read16(T2_COUNT) - c0) & 0xFFFFu;
        if (mode == 1) { uint32_t g = 100; while (g--) __asm__ volatile("nop"); }
        if (mode != 3) write32(GP1, 0x04000000u);
        if (!flat) write32(GP0, s.wd[0]);
        write32(GP0, s.wd[1]); write32(GP0, s.wd[2]); write32(GP0, s.wd[3]);
    }
    while (!(read32(GP1) & 0x10000000u)) {}
    m[KP - 1] = (read16(T2_COUNT) - c0) & 0xFFFFu;
    while (!(read32(GP1) & 0x04000000u)) {}
    m[KP] = (read16(T2_COUNT) - c0) & 0xFFFFu;
    waitReady();
}
#define KS 400
#define T1_COUNT 0x1F801110u
#define T1_MODE  0x1F801114u
#define I_MASK   0x1F801074u
static uint16_t pd[3][KS + 1];
static uint32_t hbl[3], imk[3];
/* the row: m[0] = the first primitive's own wait for bit 28, m[j] = Timer 2 between the j-th and the (j+1)-th return of bit 28
 * (primitive j's time), m[KS] to bit 26 behind the last; Timer 1 (hblanks from its mode's store) read where the test reads it */
static void row(const Shape& s, int irqOn, uint16_t* m, uint32_t* hb, uint32_t* im) {
    const int flat = s.depth == 3;
    prime(s); sync(s.blank);
    if (irqOn) ExitCriticalSection();
    *im = read32(I_MASK);
    write16(T1_MODE, 0x0100);
    uint16_t last = read16(T2_COUNT);
    for (int j = 0; j < KS; j++) {
        while (!(read32(GP1) & 0x10000000u)) {}
        if (j) { const uint16_t t = read16(T2_COUNT); m[j - 1] = (uint16_t)(t - last); last = t; }
        { uint32_t g = 100; while (g--) __asm__ volatile("nop"); }
        write32(GP1, 0x04000000u);
        if (!flat) write32(GP0, s.wd[0]);
        write32(GP0, s.wd[1]); write32(GP0, s.wd[2]); write32(GP0, s.wd[3]);
    }
    while (!(read32(GP1) & 0x10000000u)) {}
    *hb = read16(T1_COUNT);
    { const uint16_t t = read16(T2_COUNT); m[KS - 1] = (uint16_t)(t - last); last = t; }
    while (!(read32(GP1) & 0x04000000u)) {}
    { const uint16_t t = read16(T2_COUNT); m[KS] = (uint16_t)(t - last); }
    if (irqOn) EnterCriticalSection();
    waitReady();
}
static const uint32_t MAXD = 262143;
static uint32_t searchIn(const Shape& s, uint32_t phi, uint32_t lo, uint32_t hi) {
    while (lo < hi) {
        const uint32_t mid = (lo + hi) / 2, n = mid / 3, k = mid - 3 * n;
        prime(s);
        sync(s.blank);
        const uint32_t st = probe4(s.wd, phi, n, k, 1);
        if (st & 0x04000000u) hi = mid; else lo = mid + 1;
    }
    return lo;
}
/* about the row's first value when there is one (512 cycles: 9 probes), the whole range when the answer is at that bracket's edge */
static uint32_t search(const Shape& s, uint32_t phi, uint32_t base) {
    if (base) {
        const uint32_t lo = base > 400 ? base - 400 : 0, hi = lo + 1024;
        const uint32_t x = searchIn(s, phi, lo, hi);
        if (x > lo && x < hi) return x;
    }
    return searchIn(s, phi, 0, MAXD + 1);
}

static uint32_t rv[MAXS][NJ];
static uint16_t lk[6][4];
static uint32_t per[3];
int main() {
    printf("\n" TEST_NAME "\n");
    printf("A drawing timed by Timer 2 from before its first word to the first GPUSTAT read with bit 26 set, the CPU until ~1,500\n");
    printf("cycles before the end idle, reading I_STAT, reading GPUSTAT, or idle behind a GP1(04h) = 0; then GPUSTAT back to back.\n");
    printf("E: the first D with bit 26 set by one read D cycles behind the words. The start locked to Timer 0; 320 x 240.\n");
    printf("No assertions.\n\n");
    defs();
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), m0 = read16(T0_MODE), m1 = read16(T1_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP1, 0x08000000u | 1u);                                             /* 320 wide, 240 lines, NTSC, 15-bit */
    write32(GP1, 0x05000000u);                                                  /* the display area from (0,0) */
    write32(GP1, 0x06000000u | ((0x260u + 320u * 8u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | (256u << 10) | 16u);
    write32(GP1, 0x03000000u);                                                  /* the display on */
    write16(T0_MODE, 0x0003);                                                   /* Timer 0: the system clock, reset by hblank */
    write32(GP0, 0xE1000400u | tpage(0));
    write32(GP0, 0xE2000000u);
    write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u);
    write32(GP0, 0xE6000000u);
    write32(GP0, 0x02000000u); write32(GP0, xy(512, 256)); write32(GP0, xy(512, 256));                    /* the pages: 0000h */
    write32(GP0, 0x02F8F8F8u); write32(GP0, xy(0, 480)); write32(GP0, xy(256, 2));                        /* the CLUTs: 7FFFh ... */
    waitReady();
    for (int d = 0; d < 2; d++) {                                                                         /* ... and entry 0 0000h */
        write32(GP0, 0xA0000000u); write32(GP0, xy(0, 480 + d)); write32(GP0, (1u << 16) | 2u); write32(GP0, 0x7FFF0000u); waitReady();
    }
    static const uint16_t LP[6] = { 0, 500, 1001, 1502, 2003, 2136 };
    for (int p = 0; p < 6; p++) { sync(0); lockRead(LP[p]); sync(0); lockRead(LP[p]); for (int t = 0; t < 4; t++) { sync(0); lk[p][t] = (uint16_t)lockRead(LP[p]); } }
    waitReady(); loopIdle(2000); loopIstat(2000); loopStat(2000); per[0] = loopIdle(2000); per[1] = loopIstat(2000); per[2] = loopStat(2000);
    for (int i = 0; i < NS; i++) {
        if (S[i].depth < 3) texture(S[i]);
        waitReady(); write32(GP0, 0xE1000400u | tpage(S[i].depth < 3 ? S[i].depth : 2)); waitReady();
        prime(S[i]); sync(S[i].blank); probe4(S[i].wd, 0, 5000, 0, 1); waitReady(); prime(S[i]); sync(S[i].blank); probe4(S[i].wd, 0, 5000, 0, 1); waitReady();   /* the code and the texels warm */
        uint32_t base = 0;
        for (int j = 0; j < NJ; j++) { const uint32_t x = search(S[i], 269u * (uint32_t)j, base); rv[i][j] = x; if (!base || x < base) base = x; }
        if (i == 0) { row(S[i], 0, pd[0], &hbl[0], &imk[0]); row(S[i], 1, pd[1], &hbl[1], &imk[1]); }
        else row(S[i], 0, pd[2], &hbl[2], &imk[2]);
    }
    write16(T1_MODE, m1);
    waitReady();
    write32(GP0, 0xE1000400u | tpage(2));
    write16(T0_MODE, m0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int p = 0; p < 6; p++) printf("lock %4u : %u %u %u %u\n", (unsigned)LP[p], (unsigned)lk[p][0], (unsigned)lk[p][1], (unsigned)lk[p][2], (unsigned)lk[p][3]);
    printf("2,000 turns of the loop, cycles: idle %u, reading I_STAT %u, reading GPUSTAT %u\n", (unsigned)per[0], (unsigned)per[1], (unsigned)per[2]);
    printf("the marks: Timer 2 between two returns of bit 28, 16 bits (a sprite's less 65,536; a flat rectangle's whole)\n");
#ifdef BW_FILL
    static const char* RN[3] = { "fill,   interrupts off", "fill,   interrupts on ", "flat,   interrupts off" };
#else
    static const char* RN[3] = { "sprite, interrupts off", "sprite, interrupts on ", "flat,   interrupts off" };
#endif
    printf("E (one alone, ~30 lines into the frame): sprite %u, flat %u\n", (unsigned)rv[0][0], (unsigned)rv[1][0]);
    for (int r = 0; r < 3; r++) {
        uint32_t sum = 0, lo = 0xFFFFFFFFu, hi = 0;
#ifdef BW_FILL
        const uint32_t add = 0u;
#else
        const uint32_t add = r == 2 ? 0u : 65536u;
#endif
        for (int j = 0; j < KS; j++) { const uint32_t v = (uint32_t)pd[r][j] + add; if (j < KS - 1) { sum += v; if (v < lo) lo = v; if (v > hi) hi = v; } }
        printf("%s : hblanks %u, I_MASK %04x, 399 periods' sum %u (%u .. %u)\n", RN[r], (unsigned)hbl[r], (unsigned)imk[r], (unsigned)sum, (unsigned)lo, (unsigned)hi);
        for (int j = 0; j <= KS; j++) { printf(" %u", (unsigned)pd[r][j]); if (j % 20 == 19) printf("\n"); }
        printf("\n");
    }
    printf("\n" TEST_NAME ": Done.\n");
    for (;;) VSync(0);
}
