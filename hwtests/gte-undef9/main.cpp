/*
 * cpu/gte-undef9 - which of the command's own registers undefined code 31h's first vertex depth follows: each of the 64 zeroed in
 * turn (2026-12-17, the zero-reach session)
 *
 * WHY. hwtests/gte-undef8 (7001, 7502): 31h's vertex 0 SZ (487Bh on gte-undef7's inputs B after RTPS, where RTPT gives 133h)
 * moves with none of B's TRZ, VZ0, RT31-33, H, MAC3, IR3, SZ FIFO, TRX, nor with A's inputs at all - yet on gte-undef2's random
 * inputs it is RTPT's own value in 6 of 8 cases after RTPS. So it follows some other register of B. This zeroes each in turn.
 *
 * WHAT IT DOES. As gte-undef8 (RTPS sf 1 on inputs A, then 31h sf 1 on inputs B), 65 cases: B as gte-undef7's, then B with control
 * register (id - 1) zeroed (ids 1-32), data register (id - 33) zeroed (ids 33-64).
 *
 * A LINE: E id P F time, then the 32 data registers and FLAG in hex. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js gte-undef9 --frames=20000 --quiet=2500`.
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
static void inputsA() {
    for (int i = 0; i < 32; i++) gtCtrl[i] = ((0x20u + i) << 16) | (0x200u + 0x11u * i);
    for (int j = 0; j < 32; j++) gtData[j] = ((0x40u + j) << 16) | (0x300u + 0x13u * j);
}
static void inputsB(int id) {
    for (int i = 0; i < 32; i++) gtCtrl[i] = ((0x100u + i) << 16) | (0x40u + i);
    for (int j = 0; j < 32; j++) gtData[j] = ((0x140u + j) << 16) | (0x60u + j);
    gtCtrl[0] = 0x1000; gtCtrl[1] = 0; gtCtrl[2] = 0x1000; gtCtrl[3] = 0; gtCtrl[4] = 0x1000;   /* RT = identity x 1000h */
    gtCtrl[5] = 0x10; gtCtrl[6] = 0x20; gtCtrl[7] = 0x30;                                        /* TR */
    gtCtrl[24] = 0; gtCtrl[25] = 0; gtCtrl[26] = 0x100; gtCtrl[27] = 0x100; gtCtrl[28] = 0;      /* OFX OFY H DQA DQB */
    gtData[0] = 0x01020101; gtData[1] = 0x103; gtData[2] = 0x01120111; gtData[3] = 0x113; gtData[4] = 0x01220121; gtData[5] = 0x123;
    gtData[8] = gtData[9] = gtData[10] = gtData[11] = gtData[28] = 0;
    if (id >= 1 && id <= 32) gtCtrl[id - 1] = 0;
    if (id >= 33) gtData[id - 33] = 0;
}

int main() {
    printf("\ncpu/gte-undef9\n");
    printf("65 ids: E id P F time, then the 32 data registers and FLAG. No assertions.\n\n");
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    build(gtCodeP, 0x80001);
    build(gtCodeF, 0x80031);
    for (int id = 0; id < 65; id++) {
        gtEvict();
        inputsA();
        gtLoad();
        gtRun(gtCodeP);
        inputsB(id);
        gtLoad();
        const uint32_t t = gtRun(gtCodeF);
        gtSave();
        printf("E %d 80001 80031 %u", id, t);
        for (int i = 0; i < 32; i++) printf(" %x", gtOut[i]);
        printf(" %x\n", gtOut[63]);
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/gte-undef9: Done.\n");
    for (;;) VSync(0);
}
