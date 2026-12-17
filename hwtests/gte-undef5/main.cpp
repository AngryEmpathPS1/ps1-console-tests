/*
 * cpu/gte-undef5 - all 32 bits of the value an undefined command's adder starts from, after each of the 64 register reads
 * (2026-12-17, the zero-reach session)
 *
 * WHY. Undefined code 04h computes SX = (div * IR1 + S) >> 16 and SY = (div * IR2 + S) >> 16 (hwtests/gte-undef2), and S is a
 * register chosen by the CPU's last mfc2 / cfc2 (hwtests/gte-undef4, 7001 = 7502: reading FLAG selects RFC, VXY0 OFX, MAC1 MAC1...),
 * not changed by register writes. gte-undef4 saw only S >> 16. This finds the low half too, on the console: the divider latch is
 * set to exactly 1 (RTPS on H = 1, SZ3 = FFFFh), so SX = (S + IR1) >> 16, and a binary search over IR1 finds S's low 16 bits.
 *
 * WHAT IT DOES. Interrupts off. For two marker sets M (0: control i (100h + i) << 16 | (40h + i), data j (140h + j) << 16 | (60h + j);
 * 1: control i (180h + i) << 16 | (2000h + 101h * i), data j (1C0h + j) << 16 | (5000h + 103h * i)) and each read R (mfc2 0..31,
 * cfc2 0..31): every probe is - load M (IR1-IR3, IRGB 0), write IR1 / IR2 by mtc2, read R, run 04h, read SXY2. hi = SX with
 * IR1 = 0; then 16 probes find lo. A line: S set R hi lo hiY, then S = hi << 16 | lo (hiY: SY with IR2 = 0, the same S).
 *
 * No assertions. THE RULE: run it here first: `node hwtests/run.js gte-undef5 --frames=40000 --quiet=2500`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u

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

uint32_t gtCodeR[16] __attribute__((aligned(64)));
__asm__(
    ".text\n"
    ".set push\n"
    ".set noreorder\n"
    ".global gtSetIR\n"
    "gtSetIR:\n"
    "mtc2 $a0, $9\n"
    "nop\n"
    "mtc2 $a1, $10\n"
    "nop\n"
    "jr $ra\n"
    "nop\n"
    ".global gtSXY2\n"
    "gtSXY2:\n"
    "mfc2 $v0, $14\n"
    "nop\n"
    "jr $ra\n"
    "nop\n"
    ".set pop\n"
);
extern "C" { void gtSetIR(int32_t a, int32_t b); uint32_t gtSXY2(void); }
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
static void buildRead(uint32_t* code, int r) {
    code[0] = (r < 32 ? 0x480B0000u : 0x484B0000u) | ((uint32_t)(r & 31) << 11);
    code[1] = 0;
    code[2] = 0x03E00008u;
    code[3] = 0;
}
static void markers(int set) {
    for (int i = 0; i < 32; i++) gtCtrl[i] = set ? (((0x180u + i) << 16) | (0x2000u + 0x101u * i)) : (((0x100u + i) << 16) | (0x40u + i));
    for (int j = 0; j < 32; j++) gtData[j] = set ? (((0x1C0u + j) << 16) | (0x5000u + 0x103u * j)) : (((0x140u + j) << 16) | (0x60u + j));
    gtData[9] = gtData[10] = gtData[11] = gtData[28] = 0;
}
static void divOne() {                                 /* RTPS on H = 1 and SZ3 = FFFFh: the divider latch holds 1 */
    for (int i = 0; i < 32; i++) gtCtrl[i] = gtData[i] = 0;
    gtCtrl[7] = 0xFFFF; gtCtrl[26] = 1;
    gtLoad();
    gtRun(gtCodeP);
}
static int set_, reg_;
static uint32_t probe(int32_t ir1, int32_t ir2) {      /* SXY2 after 04h with S chosen by reading reg_ */
    markers(set_);
    gtLoad();
    gtSetIR(ir1, ir2);
    gtRun(gtCodeR);
    gtRun(gtCodeF);
    return gtSXY2();
}

int main() {
    printf("\ncpu/gte-undef5\n");
    printf("S set R hi lo hiY S. No assertions.\n\n");
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    build(gtCodeP, 0x01);                               /* RTPS, sf 0 */
    build(gtCodeF, 0x04);
    for (int id = 0; id < 128; id++) {
        set_ = id >> 6; reg_ = id & 63;
        buildRead(gtCodeR, reg_);
        gtEvict();
        divOne();
        const uint32_t z = probe(0, 0);
        const int hi = (int16_t)(z & 0xFFFF), hiY = (int16_t)(z >> 16);
        /* lo < 8000h iff (S - 8000h) >> 16 = hi - 1 */
        int lo;
        if ((int16_t)(probe(-0x8000, 0) & 0xFFFF) == hi - 1) {   /* lo in 0..7FFFh: the largest t with lo >= t is lo; probe IR1 = -t: hi when lo >= t */
            int a = 0, b = 0x7FFF;                            /* lo in [a, b] */
            while (a < b) { const int t = (a + b + 1) >> 1; if ((int16_t)(probe(-t, 0) & 0xFFFF) == hi) a = t; else b = t - 1; }
            lo = a;
        } else {                                            /* lo in 8000h..FFFFh: IR1 = 10000h - t gives hi + 1 when lo >= t */
            int a = 0x8000, b = 0xFFFF;
            while (a < b) { const int t = (a + b + 1) >> 1; if ((int16_t)(probe(0x10000 - t, 0) & 0xFFFF) == hi + 1) a = t; else b = t - 1; }
            lo = a;
        }
        printf("S %d %d %d %x %d %08x\n", set_, reg_, hi, lo, hiY, ((uint32_t)hi << 16) | (uint32_t)lo);
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/gte-undef5: Done.\n");
    for (;;) VSync(0);
}
