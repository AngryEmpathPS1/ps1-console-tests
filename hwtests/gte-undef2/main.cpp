/*
 * cpu/gte-undef2 - the GTE's undefined function codes, each behind a KNOWN defined command (2026-12-17, the zero-reach session)
 *
 * WHY. hwtests/gte-undef runs each undefined code twice on the same inputs; under the locked runner twelve logs on six models agree
 * on every register of all 672 cases but 24 MAC0 cells (7h / 8h), so the codes are deterministic - but their values are not any
 * simple function of the registers loaded before them (scratch/zr: 04h runs RTPS's tail on a divider result latched at 1FFFFh, and
 * its SX / SY follow neither OFX / OFY nor IR1 / IR2). They read the GTE's INTERNAL latches, which a register load does not set: in
 * gte-undef those latches come from the same code's own first run, and before that from the previous case. This test sets them:
 * a defined command P with random inputs A, then fresh random inputs B, then the undefined code F once. What changes with A while B
 * stays is a latch, and P's own internals (computable from A) say which.
 *
 * WHAT IT DOES. Interrupts off, Timer 2 at the system clock. For each of the 40 undefined codes (00h and 1Ah, exact RTPS and DCPL,
 * left out) and each of 40 cases: P cycles RTPS, RTPT, NCDT, MVMVA (random mx / v / cv), DPCT, with random sf / lm; load every
 * control and data register from A, run P, load every register from B, run F (mfc2 right behind it, bracketed by Timer 2 reads),
 * read every register back. The two code words live in two buffers built before one cache eviction, so neither runs stale code.
 *
 * A LINE: E id P F time, then the 32 data registers and FLAG in hex. A case id is the whole case: A, B, P and F come from xorshift32
 * seeded with 85EBCA6Bh * (id + 1) (A first, then B, then P's and F's command words), so any line can be rebuilt anywhere
 * (scratch/zr/gu2gen.js). No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js gte-undef2 --frames=30000 --quiet=2500` (and gte-undef2b).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define CASES 40
/* The runner keeps 256 KB of a log and the whole test prints ~326 KB, so it is two programs: gte-undef2 the first 20 codes,
 * gte-undef2b (this file with GU2_HALF 1) the last 20. Case ids are global, so either half's lines rebuild alike. */
#ifndef GU2_HALF
#define GU2_HALF 0
#endif
#define GU2_NAME (GU2_HALF ? "gte-undef2b" : "gte-undef2")

extern "C" {
uint32_t gtCtrl[32], gtData[32], gtOut[64];
uint32_t gtCodeP[16] __attribute__((aligned(64)));
uint32_t gtCodeF[16] __attribute__((aligned(64)));
void gtEnable(void);
void gtLoad(void);
void gtSave(void);
uint32_t gtRun(uint32_t* code);
void gtEvict(void);
}

__asm__(
    ".text\n"
    ".set push\n"
    ".set noreorder\n"
    ".set noat\n"
    ".global gtEnable\n"
    "gtEnable:\n"
    "mfc0 $t0, $12\n"
    "lui $t1, 0x4000\n"
    "or $t0, $t0, $t1\n"
    "mtc0 $t0, $12\n"
    "nop\n"
    "jr $ra\n"
    "nop\n"
    ".global gtLoad\n"
    "gtLoad:\n"
    "lui $t0, %hi(gtCtrl)\n"
    "addiu $t0, $t0, %lo(gtCtrl)\n"
    ".irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
    "lw $t1, (\\n*4)($t0)\n"
    "nop\n"
    "ctc2 $t1, $\\n\n"
    "nop\n"
    ".endr\n"
    "lui $t0, %hi(gtData)\n"
    "addiu $t0, $t0, %lo(gtData)\n"
    ".irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
    "lw $t1, (\\n*4)($t0)\n"
    "nop\n"
    "mtc2 $t1, $\\n\n"
    "nop\n"
    ".endr\n"
    "jr $ra\n"
    "nop\n"
    ".global gtSave\n"
    "gtSave:\n"
    "lui $t0, %hi(gtOut)\n"
    "addiu $t0, $t0, %lo(gtOut)\n"
    ".irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
    "mfc2 $t1, $\\n\n"
    "nop\n"
    "sw $t1, (\\n*4)($t0)\n"
    ".endr\n"
    ".irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
    "cfc2 $t1, $\\n\n"
    "nop\n"
    "sw $t1, (128+\\n*4)($t0)\n"
    ".endr\n"
    "jr $ra\n"
    "nop\n"
    ".balign 4096\n"
    ".global gtEvict\n"
    "gtEvict:\n"
    ".rept 1024\n"
    "nop\n"
    ".endr\n"
    "jr $ra\n"
    "nop\n"
    ".balign 64\n"
    ".global gtRun\n"
    "gtRun:\n"
    "addiu $sp, $sp, -8\n"
    "sw $ra, 0($sp)\n"
    "lui $t9, 0x1F80\n"
    ".rept 8\n"
    "nop\n"
    ".endr\n"
    "jalr $a0\n"
    "nop\n"
    "subu $v0, $v1, $v0\n"
    "andi $v0, $v0, 0xFFFF\n"
    "lw $ra, 0($sp)\n"
    "nop\n"
    "jr $ra\n"
    "addiu $sp, $sp, 8\n"
    ".set pop\n"
);

static uint32_t rng;
static uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static const uint32_t EDGE[12] = { 0, 1, 0xFFFFFFFFu, 0x7FFF, 0x8000, 0xFFFF, 0xFFFF8000u, 0x7FFFFFFF, 0x80000000u, 0x1000, 0xFFFFF000u, 0x10000 };
static uint32_t val() {
    switch (rnd() % 8) {
        case 0: case 1: case 2: return (uint32_t)((int32_t)(rnd() & 0x1FFF) - 0x1000);
        case 3: return (uint32_t)((int32_t)(rnd() & 0xFFFF) - 0x8000);
        case 4: return rnd();
        case 5: return EDGE[rnd() % 12];
        case 6: return 0;
    }
    return rnd() & 0xFFF;
}
static const uint8_t UNDEF[40] = { 0x02, 0x03, 0x04, 0x05, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0D, 0x0E, 0x0F, 0x15, 0x17, 0x18, 0x19, 0x1D, 0x1F, 0x21, 0x22,
                                   0x23, 0x24, 0x25, 0x26, 0x27, 0x2B, 0x2C, 0x2F, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x3B, 0x3C };
static const uint8_t PRIOR[5] = { 0x01, 0x30, 0x16, 0x12, 0x2A };   /* RTPS, RTPT, NCDT, MVMVA, DPCT */
static uint32_t ctlA[32], datA[32];
static void build(uint32_t* code, uint32_t cmd) {
    int n = 0;
    code[n++] = 0x97221120u;                            /* lhu v0, 1120h(t9): Timer 2 */
    code[n++] = 0;
    code[n++] = 0x4A000000u | cmd;
    code[n++] = 0x480AC800u;                            /* mfc2 t2, $25 */
    code[n++] = 0;
    code[n++] = 0x97231120u;                            /* lhu v1, 1120h(t9) */
    code[n++] = 0;
    code[n++] = 0x03E00008u;                            /* jr ra */
    code[n++] = 0;
}

int main() {
    printf("\ncpu/%s\n", GU2_NAME);
    printf("ids %d..%d: E id P F time, then the 32 data registers and FLAG. No assertions.\n\n", GU2_HALF * 20 * CASES, (GU2_HALF + 1) * 20 * CASES - 1);
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    for (int id = GU2_HALF * 20 * CASES; id < (GU2_HALF + 1) * 20 * CASES; id++) {
        rng = 0x85EBCA6Bu * (uint32_t)(id + 1); rnd(); rnd();
        for (int i = 0; i < 32; i++) ctlA[i] = val();
        for (int i = 0; i < 32; i++) datA[i] = val();
        for (int i = 0; i < 32; i++) gtCtrl[i] = val();
        for (int i = 0; i < 32; i++) gtData[i] = val();
        const uint32_t p = PRIOR[(id % CASES) % 5] | (rnd() & 0x000FE400u);
        const uint32_t f = UNDEF[id / CASES] | (rnd() & 0x000FE400u);
        build(gtCodeP, p);
        build(gtCodeF, f);
        gtEvict();
        for (int i = 0; i < 32; i++) { const uint32_t c = gtCtrl[i], d = gtData[i]; gtCtrl[i] = ctlA[i]; gtData[i] = datA[i]; ctlA[i] = c; datA[i] = d; }
        gtLoad();                                       /* A */
        gtRun(gtCodeP);
        for (int i = 0; i < 32; i++) { gtCtrl[i] = ctlA[i]; gtData[i] = datA[i]; }
        gtLoad();                                       /* B */
        const uint32_t t = gtRun(gtCodeF);
        gtSave();
        printf("E %d %x %x %u", id, p, f, t);
        for (int i = 0; i < 32; i++) printf(" %x", gtOut[i]);
        printf(" %x\n", gtOut[63]);
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/%s: Done.\n", GU2_NAME);
    for (;;) VSync(0);
}
