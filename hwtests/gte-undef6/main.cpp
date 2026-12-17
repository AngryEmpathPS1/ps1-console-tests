/*
 * cpu/gte-undef6 - do SWC2 and LWC2 move the register an undefined command's adder starts from, as MFC2 does and MTC2 does not?
 * (2026-12-17, the zero-reach session)
 *
 * WHY. hwtests/gte-undef4 / 5 (7001, 7502): the CPU's last MFC2 / CFC2 chooses the register S that undefined code 04h adds where RTPS
 * adds OFX (reading MAC1 chooses MAC1, VXY0 chooses OFX ...), and MTC2 / CTC2 writes leave it. SWC2 reads a data register to memory
 * and LWC2 writes one from memory: this asks whether they act as MFC2 and MTC2.
 *
 * WHAT IT DOES. Interrupts off. Markers as gte-undef3 (control i (100h + i) << 16 | (40h + i), data j (140h + j) << 16 | (60h + j);
 * IR1-IR3, IRGB 0). For each data register R: (a) load the markers, read MAC1 (S = MAC1), SWC2 R, run 04h; (b) load the markers, read
 * MAC1, LWC2 R from a word holding R's own marker (the same value back), run 04h. With IR1 = IR2 = 0 the pushed SXY2 is S >> 16.
 * A LINE: E id kind R time, then the 32 data registers and FLAG in hex (kind 0 SWC2, 1 LWC2). No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js gte-undef6 --frames=20000 --quiet=2500`.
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
uint32_t gtWord __attribute__((aligned(4)));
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
/* mfc2 t3, $25 (S = MAC1); nop; then swc2 / lwc2 $r, 0(a1); nop; jr ra; nop. a1 = &gtWord, passed by gtRun's caller in a1. */
static void buildMove(uint32_t* code, int kind, int r) {
    code[0] = 0x480BC800u;
    code[1] = 0;
    code[2] = (kind ? 0xC8A00000u : 0xE8A00000u) | ((uint32_t)r << 16);
    code[3] = 0;
    code[4] = 0x03E00008u;
    code[5] = 0;
}
static void markers() {
    for (int i = 0; i < 32; i++) gtCtrl[i] = ((0x100u + i) << 16) | (0x40u + i);
    for (int j = 0; j < 32; j++) gtData[j] = ((0x140u + j) << 16) | (0x60u + j);
    gtData[9] = gtData[10] = gtData[11] = gtData[28] = 0;
}
extern "C" { void gtCall(uint32_t* code, uint32_t* word); }
__asm__(
    ".text\n"
    ".set push\n"
    ".set noreorder\n"
    ".global gtCall\n"
    "gtCall:\n"
    "addiu $sp, $sp, -8\n"
    "sw $ra, 0($sp)\n"
    "jalr $a0\n"
    "nop\n"
    "lw $ra, 0($sp)\n"
    "nop\n"
    "jr $ra\n"
    "addiu $sp, $sp, 8\n"
    ".set pop\n"
);

int main() {
    printf("\ncpu/gte-undef6\n");
    printf("64 ids: E id kind R time, then the 32 data registers and FLAG. No assertions.\n\n");
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    build(gtCodeF, 0x04);
    for (int id = 0; id < 64; id++) {
        const int kind = id >> 5, r = id & 31;
        buildMove(gtCodeR, kind, r);
        gtEvict();
        markers();
        gtWord = gtData[r];
        gtLoad();
        gtCall(gtCodeR, &gtWord);
        const uint32_t t = gtRun(gtCodeF);
        gtSave();
        printf("E %d %d %d %u", id, kind, r, t);
        for (int i = 0; i < 32; i++) printf(" %x", gtOut[i]);
        printf(" %x\n", gtOut[63]);
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/gte-undef6: Done.\n");
    for (;;) VSync(0);
}
