/*
 * cpu/gte-undef3 - which register the GTE's adder starts from in an undefined command, after each of the 64 function codes (2026-12-17,
 * the zero-reach session)
 *
 * WHY. hwtests/gte-undef2 (7001, 7502): undefined code 04h is RTPS from the step after the divide - SX = (div * IR1 + S) >> 16 and
 * SY = (div * IR2 + S) >> 16 on the divider's last result, where RTPS adds OFX / OFY - and S is a REGISTER the adder was left
 * pointing at: MAC1 after each of RTPS, RTPT, NCDT, MVMVA, DPCT (40 of 40 cases), RFC after 04h itself (hwtests/gte-undef, 16 of 16,
 * twelve logs). 07h's MAC0 starts from MAC1 too where it can be solved. So what each command leaves selected is a GTE state, and
 * this asks it of every function code at once.
 *
 * WHAT IT DOES. Interrupts off, Timer 2 at the system clock. For each of the 64 function codes X, three times (random inputs and
 * random sf / lm / MVMVA fields), and for each probe F in 04h, 07h: load every register from random inputs A, run X, load every
 * register with a MARKER - control register i holds (100h + i) << 16 | (40h + i), data register j (140h + j) << 16 | (60h + j), but
 * IR1-IR3 and IRGB 0 - then run F once and read every register back. With IR1 = IR2 = 0, 04h's SX and SY are S >> 16 (S's marker
 * names the register, 100h + i or 140h + j; 0 for a 16-bit register's low-half marker); 07h's MAC0 is S plus NCLIP's products on
 * the marker SX / SY. X's own inputs and F's latches before X do not matter for S if X sets it; if X leaves it, the line says so
 * (the same S as the line before).
 *
 * A LINE: E id X F time, then the 32 data registers and FLAG in hex. id's inputs: xorshift32 seeded with 27D4EB2Fh * (id + 1)
 * (A, then X's and F's command words). No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js gte-undef3 --frames=30000 --quiet=2500`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define REPS 3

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
static const uint8_t PROBE[2] = { 0x04, 0x07 };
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
static void markers() {
    for (int i = 0; i < 32; i++) gtCtrl[i] = ((0x100u + i) << 16) | (0x40u + i);
    for (int j = 0; j < 32; j++) gtData[j] = ((0x140u + j) << 16) | (0x60u + j);
    gtData[9] = gtData[10] = gtData[11] = gtData[28] = 0;   /* IR1-IR3 and IRGB: the products 04h adds S to */
}

int main() {
    printf("\ncpu/gte-undef3\n");
    printf("%d ids: E id X F time, then the 32 data registers and FLAG. No assertions.\n\n", 64 * REPS * 2);
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    for (int id = 0; id < 64 * REPS * 2; id++) {
        rng = 0x27D4EB2Fu * (uint32_t)(id + 1); rnd(); rnd();
        for (int i = 0; i < 32; i++) gtCtrl[i] = val();
        for (int i = 0; i < 32; i++) gtData[i] = val();
        const uint32_t x = (uint32_t)(id / (REPS * 2)) | (rnd() & 0x000FE400u);
        const uint32_t f = PROBE[id & 1] | (rnd() & 0x000FE400u);
        build(gtCodeP, x);
        build(gtCodeF, f);
        gtEvict();
        gtLoad();                                       /* A */
        gtRun(gtCodeP);
        markers();
        gtLoad();
        const uint32_t t = gtRun(gtCodeF);
        gtSave();
        printf("E %d %x %x %u", id, x, f, t);
        for (int i = 0; i < 32; i++) printf(" %x", gtOut[i]);
        printf(" %x\n", gtOut[63]);
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/gte-undef3: Done.\n");
    for (;;) VSync(0);
}
