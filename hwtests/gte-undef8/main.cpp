/*
 * cpu/gte-undef8 - which inputs the stale part of undefined codes 31h / 33h / 35h follows: one input changed at a time
 * (2026-12-17, the zero-reach session)
 *
 * WHY. hwtests/gte-undef7 (7001 = 7502 on 142 of 144 lines): 31h-3Ah are RTPT with its start cut off, and the first vertex they
 * compute after the cut gets an SZ far from RTPT's (31h's vertex 0: 487Bh where RTPT gives 133h), larger by exactly 1976h after a
 * command that loops over three vertices (RTPT, NCDT) than after any other. Which inputs that stale part follows - B's (the
 * command's own), A's (the prior's) - decides the model. This changes one at a time.
 *
 * WHAT IT DOES. As gte-undef7 (prior P on inputs A, then F on inputs B), for P in RTPS, RTPT (sf 1), F in 31h, 33h, 35h (sf 1), and
 * 16 variants v of the inputs: 0 none; B's 1 TRZ + 1000h, 2 VZ0 203h, 3 RT31 100h, 4 RT33 2000h, 5 RT32 100h, 6 H 200h, 7 MAC3 0,
 * 8 IR3 1000h, 15 TRX 1010h, 14 SZ0-3 0; A's 9 TRZ 30h, 10 VZ0 0, 11 VZ2 0, 12 RT row 3 (0, 0, 1000h), 13 all zero.
 *
 * A LINE: E id v P F time, then the 32 data registers and FLAG in hex. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js gte-undef8 --frames=20000 --quiet=2500`.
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
static void inputsA(int v) {
    for (int i = 0; i < 32; i++) gtCtrl[i] = ((0x20u + i) << 16) | (0x200u + 0x11u * i);
    for (int j = 0; j < 32; j++) gtData[j] = ((0x40u + j) << 16) | (0x300u + 0x13u * j);
    if (v == 9) gtCtrl[7] = 0x30;
    if (v == 10) gtData[1] = 0;
    if (v == 11) gtData[5] = 0;
    if (v == 12) { gtCtrl[3] = 0; gtCtrl[4] = 0x1000; }
    if (v == 13) for (int i = 0; i < 32; i++) gtCtrl[i] = gtData[i] = 0;
}
static void inputsB(int v) {
    for (int i = 0; i < 32; i++) gtCtrl[i] = ((0x100u + i) << 16) | (0x40u + i);
    for (int j = 0; j < 32; j++) gtData[j] = ((0x140u + j) << 16) | (0x60u + j);
    gtCtrl[0] = 0x1000; gtCtrl[1] = 0; gtCtrl[2] = 0x1000; gtCtrl[3] = 0; gtCtrl[4] = 0x1000;   /* RT = identity x 1000h */
    gtCtrl[5] = 0x10; gtCtrl[6] = 0x20; gtCtrl[7] = 0x30;                                        /* TR */
    gtCtrl[24] = 0; gtCtrl[25] = 0; gtCtrl[26] = 0x100; gtCtrl[27] = 0x100; gtCtrl[28] = 0;      /* OFX OFY H DQA DQB */
    gtData[0] = 0x01020101; gtData[1] = 0x103; gtData[2] = 0x01120111; gtData[3] = 0x113; gtData[4] = 0x01220121; gtData[5] = 0x123;
    gtData[8] = gtData[9] = gtData[10] = gtData[11] = gtData[28] = 0;
    if (v == 1) gtCtrl[7] = 0x1030;
    if (v == 2) gtData[1] = 0x203;
    if (v == 3) gtCtrl[3] = 0x100;
    if (v == 4) gtCtrl[4] = 0x2000;
    if (v == 5) gtCtrl[3] = 0x01000000;
    if (v == 6) gtCtrl[26] = 0x200;
    if (v == 7) gtData[27] = 0;
    if (v == 8) gtData[11] = 0x1000;
    if (v == 14) gtData[16] = gtData[17] = gtData[18] = gtData[19] = 0;
    if (v == 15) gtCtrl[5] = 0x1010;
}
static const uint32_t PR[2] = { 0x80001, 0x80030 };
static const uint32_t FN[3] = { 0x80031, 0x80033, 0x80035 };

int main() {
    printf("\ncpu/gte-undef8\n");
    printf("96 ids: E id v P F time, then the 32 data registers and FLAG. No assertions.\n\n");
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    for (int id = 0; id < 96; id++) {
        const int v = id % 16, p = (id / 16) & 1, f = id / 32;
        build(gtCodeP, PR[p]);
        build(gtCodeF, FN[f]);
        gtEvict();
        inputsA(v);
        gtLoad();
        gtRun(gtCodeP);
        inputsB(v);
        gtLoad();
        const uint32_t t = gtRun(gtCodeF);
        gtSave();
        printf("E %d %d %x %x %u", id, v, PR[p], FN[f], t);
        for (int i = 0; i < 32; i++) printf(" %x", gtOut[i]);
        printf(" %x\n", gtOut[63]);
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/gte-undef8: Done.\n");
    for (;;) VSync(0);
}
