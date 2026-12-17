/*
 * cpu/gte-undef7 - what the GTE's undefined codes 31h-3Bh compute in place of RTPT's steps they skip, after twelve known priors
 * (2026-12-17, the zero-reach session)
 *
 * WHY. hwtests/gte-undef2 (7001 = 7502): 31h-3Bh are RTPT with more and more of its start cut off - 31h misses only vertex 0's SZ
 * and SXY, 3Bh is undefined code 04h (the step after the last divide) - and what the cut-off steps leave depends on the command
 * BEFORE: 31h's vertex 0 SZ is wrong in 2 of 8 cases after RTPS, 8 of 8 after MVMVA and NCDT, 6 of 8 after RTPT and DPCT. No
 * single operand swap from either input set explains it (scratch/zr/z31c.js, z31e.js). This runs each code after twelve known
 * priors on inputs that decode: RT the identity x 1000h, TR (10h, 20h, 30h), V0-V2 1xxh, so RTPT's every MAC, IR and SZ is TR + V
 * and a stale part shows as itself.
 *
 * WHAT IT DOES. Interrupts off, Timer 2 at the system clock. For each code F in 30h (RTPT itself, the reference), 31h-3Bh (sf 1,
 * lm 0) and each prior P (RTPS sf 1, RTPT, RTPS sf 0, MVMVA RT.V0+TR, MVMVA LLM.IR, NCDT, DPCT, NCDS, NCLIP, SQR, AVSZ3, 04h):
 * load every register from the prior's inputs A (control i (20h + i) << 16 | (200h + 11h i), data j (40h + j) << 16 | (300h + 13h j)),
 * run P (its block ends mfc2 $25), load the decoding inputs B, run F once, read every register back.
 *
 * A LINE: E id P F time, then the 32 data registers and FLAG in hex. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js gte-undef7 --frames=20000 --quiet=2500`.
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


static const uint32_t PRIOR[12] = { 0x80001, 0x80030, 0x00001, 0x80012, 0xBE012, 0x80016, 0x8002A, 0x80013, 0x00006, 0x80028, 0x0002D, 0x80004 };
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
static void inputsA() {
    for (int i = 0; i < 32; i++) gtCtrl[i] = ((0x20u + i) << 16) | (0x200u + 0x11u * i);
    for (int j = 0; j < 32; j++) gtData[j] = ((0x40u + j) << 16) | (0x300u + 0x13u * j);
}
static void inputsB() {
    for (int i = 0; i < 32; i++) gtCtrl[i] = ((0x100u + i) << 16) | (0x40u + i);
    for (int j = 0; j < 32; j++) gtData[j] = ((0x140u + j) << 16) | (0x60u + j);
    gtCtrl[0] = 0x1000; gtCtrl[1] = 0; gtCtrl[2] = 0x1000; gtCtrl[3] = 0; gtCtrl[4] = 0x1000;   /* RT = identity x 1000h */
    gtCtrl[5] = 0x10; gtCtrl[6] = 0x20; gtCtrl[7] = 0x30;                                        /* TR */
    gtCtrl[24] = 0; gtCtrl[25] = 0; gtCtrl[26] = 0x100; gtCtrl[27] = 0x100; gtCtrl[28] = 0;      /* OFX OFY H DQA DQB */
    gtData[0] = 0x01020101; gtData[1] = 0x103; gtData[2] = 0x01120111; gtData[3] = 0x113; gtData[4] = 0x01220121; gtData[5] = 0x123;
    gtData[8] = gtData[9] = gtData[10] = gtData[11] = gtData[28] = 0;
}

int main() {
    printf("\ncpu/gte-undef7\n");
    printf("144 ids: E id P F time, then the 32 data registers and FLAG. No assertions.\n\n");
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    for (int id = 0; id < 144; id++) {
        const uint32_t p = PRIOR[id % 12], f = 0x80000u | (0x30u + (uint32_t)(id / 12));
        build(gtCodeP, p);
        build(gtCodeF, f);
        gtEvict();
        inputsA();
        gtLoad();
        gtRun(gtCodeP);
        inputsB();
        gtLoad();
        const uint32_t t = gtRun(gtCodeF);
        gtSave();
        printf("E %d %x %x %u", id, p, f, t);
        for (int i = 0; i < 32; i++) printf(" %x", gtOut[i]);
        printf(" %x\n", gtOut[63]);
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/gte-undef7: Done.\n");
    for (;;) VSync(0);
}
