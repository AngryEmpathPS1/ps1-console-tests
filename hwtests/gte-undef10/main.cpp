/*
 * cpu/gte-undef10 - the linear form of undefined code 31h's first vertex depth: each 16-bit half of the command's registers raised
 * by 400h in turn, every case from the same start (2026-12-17, the zero-reach session)
 *
 * WHY. hwtests/gte-undef9 (7001): 31h's vertex 0 SZ follows S (MAC1 here, the CPU's last read: zeroing it drops SZ by exactly
 * S >> 12), RT11 and VXY0, LCM's second row, VZ1 - but some cases looked carried from the case before. This gives each case the
 * same start (RTPT then RTPS on inputs A before every 31h) and moves one half at a time by 400h: SZ moves by (coefficient / 4).
 *
 * WHAT IT DOES. 129 cases: id 0 gte-undef7's B; ids 1-64 B with register (id - 1) (control 0-31, then data 0-31) + 400h in its LOW
 * half; ids 65-128 + 400h in its HIGH half (+ 4000000h).
 *
 * A LINE: E id P F time, then the 32 data registers and FLAG in hex. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js gte-undef10 --frames=20000 --quiet=2500`.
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
    if (id >= 1) { const int k = (id - 1) & 63; const uint32_t d = id <= 64 ? 0x400u : 0x04000000u; if (k < 32) gtCtrl[k] += d; else gtData[k - 32] += d; }
}

int main() {
    printf("\ncpu/gte-undef10\n");
    printf("129 ids: E id P F time, then the 32 data registers and FLAG. No assertions.\n\n");
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    build(gtCodeR, 0x80030);
    build(gtCodeP, 0x80001);
    build(gtCodeF, 0x80031);
    for (int id = 0; id < 129; id++) {
        gtEvict();
        inputsA();
        gtLoad();
        gtRun(gtCodeR);                                 /* the same start for every case: RTPT, then RTPS, on A */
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
    printf("\ncpu/gte-undef10: Done.\n");
    for (;;) VSync(0);
}
