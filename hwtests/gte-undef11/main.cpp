/*
 * cpu/gte-undef11 - undefined code 31h's first vertex depth, exactly: one light-colour matrix entry, RT11 or VX0 set at a time, the
 * rest of the matrix zero, from two starts (2026-12-17, the zero-reach session)
 *
 * WHY. hwtests/gte-undef10 (7001): 31h's vertex 0 depth sum is S + 2 x RT11 x VX0 + LG2 x a + LG3 x b + c, a and b stale values
 * (LG2 + 400h saturated SZ; LG3's b near 17FFFh), and it read larger after a start with an RTPT in it than without (gte-undef7/8: by
 * 1976h). Here the LCM is all zero but the one entry under test, and each entry takes ten values whose floors (SZ = sum >> 12) pin
 * a and b to the unit; LR / LB rows and LG1 show whether any other entry joins in.
 *
 * WHAT IT DOES. Start 0: RTPS on inputs A; start 1: RTPT then RTPS on A. Then inputs B (gte-undef7's, LCM zeroed, MAC1 - the S the
 * block's last read leaves - 800000h) with case k's change, and 31h. 46 cases x 2 starts.
 *
 * A LINE: E id P F time, then the 32 data registers and FLAG in hex; id = start x 100 + k. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js gte-undef11 --frames=20000 --quiet=2500`.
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
    gtCtrl[16] = gtCtrl[17] = gtCtrl[18] = gtCtrl[19] = gtCtrl[20] = 0;                         /* the LCM, zero */
    gtData[25] = 0x800000;                                                                       /* MAC1: S */
    static const uint16_t V[10] = { 0x100, 0x101, 0x103, 0x107, 0x10F, 0x11F, 0x13F, 0x17F, 0x1FF, 0x80 };
    const int k = id % 100;
    if (k >= 1 && k <= 10) gtCtrl[18] = V[k - 1];                 /* LG2 */
    else if (k >= 11 && k <= 20) gtCtrl[18] = (uint32_t)V[k - 11] << 16;   /* LG3 */
    else if (k >= 21 && k <= 30) gtCtrl[17] = (uint32_t)V[k - 21] << 16;   /* LG1 */
    else if (k == 31) gtCtrl[16] = 0x100;                         /* LR1 */
    else if (k == 32) gtCtrl[16] = 0x1000000;                     /* LR2 */
    else if (k == 33) gtCtrl[17] = 0x100;                         /* LR3 */
    else if (k == 34) gtCtrl[19] = 0x100;                         /* LB1 */
    else if (k == 35) gtCtrl[19] = 0x1000000;                     /* LB2 */
    else if (k == 36) gtCtrl[20] = 0x100;                         /* LB3 */
    else if (k == 37) { gtCtrl[16] = 0x01100050; gtCtrl[17] = 0x01110051; gtCtrl[18] = 0x01120052; gtCtrl[19] = 0x01130053; gtCtrl[20] = 0x54; gtData[25] = 0x1590079; }   /* gte-undef10's base */
    else if (k >= 38 && k <= 41) { static const uint16_t R[4] = { 0x1001, 0x1010, 0x1100, 0 }; gtCtrl[0] = R[k - 38]; }   /* RT11 */
    else if (k >= 42 && k <= 45) { static const uint16_t X[4] = { 0x102, 0x111, 0x201, 0 }; gtData[0] = 0x01020000u | X[k - 42]; }   /* VX0 */
}

int main() {
    printf("\ncpu/gte-undef11\n");
    printf("92 ids (start x 100 + case): E id P F time, then the 32 data registers and FLAG. No assertions.\n\n");
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    build(gtCodeR, 0x80030);
    build(gtCodeP, 0x80001);
    build(gtCodeF, 0x80031);
    for (int n = 0; n < 92; n++) {
        const int id = (n / 46) * 100 + n % 46;
        gtEvict();
        inputsA();
        gtLoad();
        if (id >= 100) { gtRun(gtCodeR); gtLoad(); }    /* start 1: RTPT first */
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
    printf("\ncpu/gte-undef11: Done.\n");
    for (;;) VSync(0);
}
