/*
 * cpu/gte-undef4 - does the last register the CPU READ from the GTE set the register an undefined command's adder starts from?
 * (2026-12-17, the zero-reach session)
 *
 * WHY. Undefined code 04h computes SX = (div * IR1 + S) >> 16 where RTPS adds OFX. hwtests/gte-undef3 (7001 x2, 7502): S is MAC1
 * after every one of the 64 function codes - and every command block there ends with `mfc2 t2, $25`, MAC1. hwtests/gte-undef
 * (twelve logs): S is RFC, where the CPU read all 32 data registers (mfc2) then all 32 control registers (cfc2) between the two
 * runs. So S may be the GTE's register-read address, left where the CPU's last mfc2 / cfc2 put it. This asks it of all 64.
 *
 * WHAT IT DOES. Interrupts off. For each of 64 reads R (mfc2 0..31, then cfc2 0..31), in two orders: (a) load every register with
 * the MARKERS of gte-undef3 (control i (100h + i) << 16 | (40h + i), data j (140h + j) << 16 | (60h + j); IR1-IR3, IRGB 0), read R
 * (from code built for it: the read, a nop, return), run 04h; (b) read R, load the markers, run 04h. Then every register back.
 * With IR1 = IR2 = 0 the SXY2 that 04h pushes is S >> 16 in both halves: the marker of the register S came from.
 *
 * A LINE: E id order R F time, then the 32 data registers and FLAG in hex (R: 0-31 mfc2, 32-63 cfc2). No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js gte-undef4 --frames=30000 --quiet=2500`.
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
static void buildRead(uint32_t* code, int r) {         /* mfc2 / cfc2 t3, $r; nop; jr ra; nop */
    code[0] = (r < 32 ? 0x480B0000u : 0x484B0000u) | ((uint32_t)(r & 31) << 11);
    code[1] = 0;
    code[2] = 0x03E00008u;
    code[3] = 0;
}
static void markers() {
    for (int i = 0; i < 32; i++) gtCtrl[i] = ((0x100u + i) << 16) | (0x40u + i);
    for (int j = 0; j < 32; j++) gtData[j] = ((0x140u + j) << 16) | (0x60u + j);
    gtData[9] = gtData[10] = gtData[11] = gtData[28] = 0;
}

int main() {
    printf("\ncpu/gte-undef4\n");
    printf("128 ids: E id order R F time, then the 32 data registers and FLAG. No assertions.\n\n");
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    for (int id = 0; id < 128; id++) {
        const int order = id >> 6, r = id & 63;
        const uint32_t f = 0x04;
        build(gtCodeF, f);
        buildRead(gtCodeR, r);
        gtEvict();
        markers();
        if (order == 0) { gtLoad(); gtRun(gtCodeR); }
        else { gtRun(gtCodeR); gtLoad(); }
        const uint32_t t = gtRun(gtCodeF);
        gtSave();
        printf("E %d %d %d %x %u", id, order, r, f, t);
        for (int i = 0; i < 32; i++) printf(" %x", gtOut[i]);
        printf(" %x\n", gtOut[63]);
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/gte-undef4: Done.\n");
    for (;;) VSync(0);
}
