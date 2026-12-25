/*
 * cpu/slip-cold - a RAM store beside a load in COLD code at every place of the DRAM refresh: every length and how often (cold-io, 2026-12-23)
 *
 * WHY. hwtests/pair-mid keeps the fastest of six tries, and an emulator now and then has one try 5 or more cycles faster than any of ten console logs. Which cells that hits depends on where the refresh stood when the test began.
 * hwtests/slip-hist (clock-map) takes the start out for cached code by counting every length of thousands of runs at random places of the refresh; this is the same for cold code: do the consoles ever have the fast try, and how often?
 *
 * WHAT IT DOES. pair-mid's block, every line cold, first word at I-cache index 400h: T2; a no-ops; X; b no-ops; Y; c no-ops; T2 (the middle); T2 (the end). Interrupts off, Timer 2 at the system clock.
 * X Y as pair-mid numbers them: 1 sw A, 2 sw B (32 KB on), 3 lw A, 4 lw B, 5 lhu I_STAT, 6 lhu SPUSTAT; the eight pairs of a RAM store and a load. a 0..6, b 0..2, c 0..3: 672 blocks, 4,096 runs each.
 * Before each run other code takes the block's cache lines, then a cached wait of 0 to 255 cycles (random, the same numbers for every block) and 16 no-ops.
 *
 * READ IT LIKE THIS. H X Y a b c, then M and the middle read's value:runs, the shortest first, then E and the same for the end read. The set of values and their shares are the rule; the counts move by a few tens from start to start.
 * 127 stands for 127 and more. There are no assertions - compare against your emulator.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
enum { RUNS = 4096 };

extern "C" {
uint32_t scSandbox[0x2200] __attribute__((aligned(1024)));
uint32_t scBuf[2048] __attribute__((aligned(4096)));
uint16_t scMid[128], scEnd[128];
void scRun(uint32_t* code, uint16_t* mid, uint16_t* end, int runs);
}
#define scCode (scBuf + 0x100)                       /* cache index 400h */

/* scRun sits at cache index 0 to 1FFh, scEvict at 400h to 5FFh: only the block's own lines are taken away */
__asm__(
    ".text\n"
    ".set push\n"
    ".set noreorder\n"
    ".set noat\n"
    ".balign 4096\n"
    ".global scRun\n"
    "scRun:\n"
    "addiu $sp, $sp, -40\n"
    "sw $ra, 0($sp)\n"
    "sw $s0, 4($sp)\n"
    "sw $s1, 8($sp)\n"
    "sw $s2, 12($sp)\n"
    "sw $s3, 16($sp)\n"
    "sw $s4, 20($sp)\n"
    "sw $s5, 24($sp)\n"
    "sw $s6, 28($sp)\n"
    "sw $s7, 32($sp)\n"
    "addu $s4, $a0, $zero\n"
    "addu $s5, $a1, $zero\n"
    "addu $s6, $a2, $zero\n"
    "addu $s7, $a3, $zero\n"
    "lui $s1, 0x0123\n"
    "ori $s1, $s1, 0x4567\n"
    "lui $s0, %hi(scSandbox)\n"
    "addiu $s0, $s0, %lo(scSandbox)\n"
    "lui $s3, 1\n"
    "addiu $s3, $s3, -32768\n"
    "addu $s3, $s3, $s0\n"
    "lui $s2, 0x1F80\n"
    "ori $s2, $s2, 0x1000\n"
    "1:\n"
    "sll $t1, $s1, 13\n"
    "xor $s1, $s1, $t1\n"
    "srl $t1, $s1, 17\n"
    "xor $s1, $s1, $t1\n"
    "sll $t1, $s1, 5\n"
    "xor $s1, $s1, $t1\n"
    "la $t7, scEvict\n"
    "jalr $t7\n"
    "nop\n"
    "srl $t8, $s1, 24\n"
    "andi $t9, $t8, 1\n"
    "srl $t8, $t8, 1\n"
    "2:\n"
    "bnez $t8, 2b\n"
    "addiu $t8, $t8, -1\n"
    "bnez $t9, 3f\n"
    "nop\n"
    "nop\n"
    "3:\n"
    ".rept 16\n"
    "nop\n"
    ".endr\n"
    "li $t0, 1\n"
    "jalr $s4\n"
    "nop\n"
    "subu $t3, $t3, $v0\n"
    "subu $v0, $v1, $v0\n"
    "andi $t3, $t3, 0xFFFF\n"
    "andi $v0, $v0, 0xFFFF\n"
    "sltiu $at, $t3, 128\n"
    "bnez $at, 4f\n"
    "nop\n"
    "li $t3, 127\n"
    "4:\n"
    "sltiu $at, $v0, 128\n"
    "bnez $at, 5f\n"
    "nop\n"
    "li $v0, 127\n"
    "5:\n"
    "sll $t3, $t3, 1\n"
    "addu $t3, $t3, $s5\n"
    "lhu $t1, 0($t3)\n"
    "nop\n"
    "addiu $t1, $t1, 1\n"
    "sh $t1, 0($t3)\n"
    "sll $v0, $v0, 1\n"
    "addu $v0, $v0, $s6\n"
    "lhu $t1, 0($v0)\n"
    "nop\n"
    "addiu $t1, $t1, 1\n"
    "sh $t1, 0($v0)\n"
    "addiu $s7, $s7, -1\n"
    "bnez $s7, 1b\n"
    "nop\n"
    "lw $ra, 0($sp)\n"
    "lw $s0, 4($sp)\n"
    "lw $s1, 8($sp)\n"
    "lw $s2, 12($sp)\n"
    "lw $s3, 16($sp)\n"
    "lw $s4, 20($sp)\n"
    "lw $s5, 24($sp)\n"
    "lw $s6, 28($sp)\n"
    "lw $s7, 32($sp)\n"
    "jr $ra\n"
    "addiu $sp, $sp, 40\n"
    ".balign 1024\n"
    "scEvict:\n"
    ".rept 126\n"
    "nop\n"
    ".endr\n"
    "jr $ra\n"
    "nop\n"
    ".set pop\n"
);

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define S0 16u
#define S2 18u
#define S3 19u
#define T0 8u
static const uint8_t XY[8][2] = { { 1, 3 }, { 1, 4 }, { 1, 5 }, { 1, 6 }, { 3, 1 }, { 3, 2 }, { 5, 1 }, { 5, 2 } };
static uint32_t kind(int k, uint32_t rt) {
    switch (k) {
        case 1: return I(0x2B, S0, T0, 0x040);      /* sw A */
        case 2: return I(0x2B, S3, T0, 0x040);      /* sw B */
        case 3: return I(0x23, S0, rt, 0x080);      /* lw A */
        case 4: return I(0x23, S3, rt, 0x080);      /* lw B */
        case 5: return I(0x25, S2, rt, 0x070);      /* lhu I_STAT */
        case 6: return I(0x25, S2, rt, 0xDAE);      /* lhu SPUSTAT */
    }
    return 0;
}
static void build(int x, int y, int a, int b, int c) {
    int n = 0;
    volatile uint32_t* p = scCode;
    p[n++] = I(0x25, S2, 2, 0x120);                 /* lhu v0, T2 */
    for (int i = 0; i < a; i++) p[n++] = 0;
    p[n++] = kind(x, 12);
    for (int i = 0; i < b; i++) p[n++] = 0;
    p[n++] = kind(y, 13);
    for (int i = 0; i < c; i++) p[n++] = 0;
    p[n++] = I(0x25, S2, 11, 0x120);                /* lhu t3, T2 */
    p[n++] = I(0x25, S2, 3, 0x120);                 /* lhu v1, T2 */
    p[n++] = 0;
    p[n++] = 0x03E00008u;                           /* jr ra */
    p[n++] = 0;
}

int main() {
    printf("\ncpu/slip-cold\n");
    printf("T2; a nops; X; b nops; Y; c nops; T2; T2, cold, %d runs at random places of the refresh. H X Y a b c M middle:runs E end:runs.\n", RUNS);
    printf("No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    for (int q = 0; q < 8; q++)
        for (int a = 0; a < 7; a++)
            for (int b = 0; b < 3; b++)
                for (int c = 0; c < 4; c++) {
                    build(XY[q][0], XY[q][1], a, b, c);
                    for (int i = 0; i < 128; i++) scMid[i] = scEnd[i] = 0;
                    scRun(scCode, scMid, scEnd, RUNS);
                    printf("H %d %d %d %d %d M", XY[q][0], XY[q][1], a, b, c);
                    for (int i = 0; i < 128; i++) if (scMid[i]) printf(" %d:%d", i, scMid[i]);
                    printf(" E");
                    for (int i = 0; i < 128; i++) if (scEnd[i]) printf(" %d:%d", i, scEnd[i]);
                    printf("\n");
                }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ncpu/slip-cold: Done.\n");
    for (;;) VSync(0);
}
