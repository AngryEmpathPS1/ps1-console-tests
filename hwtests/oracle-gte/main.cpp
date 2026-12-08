/*
 * cpu/oracle-gte - the GTE as an oracle: run a batch of register sets and commands that the HOST patched into this exe
 * (2026-12-08, docs/FEATURE-PLAN.md row 3; tools/oracle.js writes the block, runs it on a console, the JS core and the Rust one).
 *
 * THE BLOCK: 'OGTE', the number of cases (at most 64), then 65 words a case: the command, 32 control registers, 32 data
 * registers. As built it holds one case (all registers zero, RTPS), so the program runs on its own.
 * PRINTS, per case: "I n hash" - FNV-1a over the case's 65 words as the console read them (the host's precondition: these are the
 * inputs it sent) - then "R n time" and the 32 data and 32 control registers after the command, in hex. time is Timer 2 across
 * the command and the mfc2 behind it (a refresh can add about 5). Interrupts off, no disc. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define CASES 64
#define WORDS 65

__attribute__((used)) static volatile const uint32_t BATCH[2 + CASES * WORDS] = { 0x4554474Fu /* 'OGTE' */, 1, 0x00180001u };

extern "C" {
uint32_t gtCtrl[32], gtData[32], gtOut[64];
uint32_t gtCode[16] __attribute__((aligned(16)));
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

static void build(uint32_t cmd) {
    int n = 0;
    gtCode[n++] = 0x97221120u;                          /* lhu v0, 1120h(t9): Timer 2 */
    gtCode[n++] = 0;
    gtCode[n++] = 0x4A000000u | cmd;
    gtCode[n++] = 0x480AC800u;                          /* mfc2 t2, $25 */
    gtCode[n++] = 0;
    gtCode[n++] = 0x97231120u;                          /* lhu v1, 1120h(t9) */
    gtCode[n++] = 0;
    gtCode[n++] = 0x03E00008u;                          /* jr ra */
    gtCode[n++] = 0;
}
int main() {
    printf("\ncpu/oracle-gte\n");
    const uint32_t n = BATCH[1] > CASES ? CASES : BATCH[1];
    printf("cases %u\n", (unsigned)n);
    EnterCriticalSection();
    gtEnable();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    for (uint32_t i = 0; i < n; i++) {
        const uint32_t at = 2 + i * WORDS;
        uint32_t h = 2166136261u;
        for (int w = 0; w < WORDS; w++) { uint32_t v = BATCH[at + w]; for (int b = 0; b < 4; b++) { h = (h ^ (v & 255)) * 16777619u; v >>= 8; } }
        const uint32_t cmd = BATCH[at];
        for (int r = 0; r < 32; r++) { gtCtrl[r] = BATCH[at + 1 + r]; gtData[r] = BATCH[at + 33 + r]; }
        build(cmd);
        gtEvict();
        gtLoad();
        gtRun(gtCode);
        gtLoad();
        const uint32_t t = gtRun(gtCode);
        gtSave();
        printf("I %u %x\n", (unsigned)i, (unsigned)h);
        printf("R %u %u", (unsigned)i, (unsigned)t);
        for (int r = 0; r < 64; r++) printf(" %x", (unsigned)gtOut[r]);
        printf("\n");
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("Done.\n");
    return 0;
}
