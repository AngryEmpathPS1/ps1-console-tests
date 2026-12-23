/*
 * cpu/icache-iblksz1 - which words an I-cache miss makes valid with two-word and four-word fills, read by what runs (queue session, 2026-12-22)
 *
 * WHY. The mutant icache-fill-iblksz (a word-0 miss with FFFE0130h bits 8-9 = 0 fills three words, not two) survives every gate: hwtests/biu-sched has the setting, but prints
 * ranges of times. This prints values. It also reads the rule v0.377.539 took from those times: a refill whose tag matches keeps the line's other valid words.
 *
 * HOW (hwtests/icache-valid's). The I-cache does not watch stores. A line pair (8 words of nop, then jr ra) starts invalid; it is entered at word A - a jr ra planted at A, its delay
 * slot at A + 1, so only those two are fetched - then, for a pair A B, at word B the same way (where the first fill left word B valid, its old nop runs and the entry
 * runs on to the jr ra after word 7: "0 then 1" fills every word on every rule). Then all 8 words become "addiu t9, t9, 1" in RAM (KSEG1 stores) and the line is entered
 * at word k with t9 = 0: only bit k's own word is looked at - it ran the new code (from RAM, so it was invalid) or the old (valid). One fresh fill per k. Printed: V = valid, . = not,
 * for words 0-7.
 *
 * READING WORD k. The word at k is executed alone: words k + 1 and k + 2 become jr ra / nop first, in RAM; where they are still cached they run old code (nop, or a planted jr ra), so
 * the pass may run on to the jr ra after word 7. The probe word adds 100h, every other new word nothing, so t9 = 100h or 0 says word k alone.
 *
 * Interrupts off; the setting is written by uncached code with four nops after it (biu-sched's way), and put back before each print. Settings 0 (two words) and 1 (four, the kernel's) only.
 * There are no assertions - compare against your emulator.
 * THE RULE: `node tools/hwrunner.js icache-iblksz1 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" {
uint32_t ibBuf[2048] __attribute__((aligned(4096)));
uint32_t ibEnter(uint32_t* at);
}
#define CODE (ibBuf + 0x100)                         /* cache index 400h */
__asm__(
    ".text\n.set push\n.set noreorder\n.balign 16\n"
    ".global ibEnter\n"
    "ibEnter:\n"
    "addiu $sp, $sp, -8\n"
    "sw $ra, 0($sp)\n"
    "move $t9, $zero\n"
    "jalr $a0\n"
    "nop\n"
    "move $v0, $t9\n"
    "lw $ra, 0($sp)\n"
    "nop\n"
    "jr $ra\n"
    "addiu $sp, $sp, 8\n"
    ".set pop\n");

static void __attribute__((noinline, aligned(64))) setBiuCode(uint32_t v) {
    __asm__ volatile(".set push\n.set noreorder\nsw %0, 0(%1)\nnop\nnop\nnop\nnop\n.set pop\n" : : "r"(v), "r"(0xFFFE0130u) : "memory");
}
static void setBiu(uint32_t v) { ((void (*)(uint32_t))(((uint32_t)setBiuCode & 0x1FFFFFFFu) | 0xA0000000u))(v); }
static uint32_t* un(uint32_t* p) { return (uint32_t*)(((uint32_t)p & 0x1FFFFFFFu) | 0xA0000000u); }
typedef uint32_t (*enterfn)(uint32_t*);
#define JR 0x03E00008u
#define ADD 0x27390100u                              /* addiu t9, t9, 100h */

static void flushCache() {
    __asm__ volatile("li $t2, 0xA0\n\tli $t1, 0x44\n\tjalr $t2\n\tnop\n\t"
                     :::"t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "t8", "t9", "v0", "v1", "a0", "a1", "a2", "a3", "ra", "memory");
}
static void code(uint32_t w0, int at) {              /* every word w0; jr ra at `at` (or none, -1), and always after word 7 */
    volatile uint32_t* p = un(CODE);
    for (int i = 0; i < 8; i++) p[i] = w0;
    if (at >= 0) p[at] = JR;
    p[8] = JR; p[9] = 0; p[10] = JR; p[11] = 0;
    (void)p[11];
}
/* one cell: the bits of the words valid after entering at a, then at b (-1: no second entry) */
static uint32_t cell(uint32_t biu, int a, int b) {
    enterfn enter = (enterfn)un((uint32_t*)ibEnter);
    uint32_t bits = 0;
    for (int k = 0; k < 8; k++) {
        code(0, a);
        flushCache();                                /* (the kernel's: it writes FFFE0130h itself, so the setting goes in after it) */
        setBiu(biu);
        enter(CODE + a);
        if (b >= 0) { code(0, b); enter(CODE + b); }
        volatile uint32_t* p = un(CODE);
        for (int i = 0; i < 8; i++) p[i] = 0;
        p[k] = ADD; p[k + 1] = JR; p[k + 2] = 0; p[8] = JR; p[9] = 0;
        (void)p[9];
        if (enter(CODE + k) == 0) bits |= 1u << k;
        setBiu(0x1E988u);
    }
    return bits;
}
static void show(const char* what, int a, int b, uint32_t v) {
    char s[9];
    for (int i = 0; i < 8; i++) s[i] = (v >> i) & 1 ? 'V' : '.';
    s[8] = 0;
    if (b < 0) printf("IBLK %s enter %d      valid %s\n", what, a, s);
    else printf("IBLK %s enter %d then %d valid %s\n", what, a, b, s);
}
int main() {
    static const int8_t SEQ[][2] = { { 0, -1 }, { 1, -1 }, { 2, -1 }, { 3, -1 }, { 2, 0 }, { 0, 2 }, { 1, 0 }, { 0, 1 }, { 3, 0 }, { 3, 1 }, { 3, 2 } };
    printf("\ncpu/icache-iblksz1\n");
    printf("Words 0-7 valid (V) after the line is entered at a word, then at another (a second entry at a word already valid runs on to word 7).\n");
    printf("IBLK 2w: FFFE0130h = 1E888h (two-word fills); 4w: 1E988h (the kernel's four). No assertions.\n\n");
    for (int s = 0; s < 2; s++)
        for (unsigned i = 0; i < sizeof SEQ / sizeof SEQ[0]; i++) {
            EnterCriticalSection();
            const uint32_t v = cell(s ? 0x1E988u : 0x1E888u, SEQ[i][0], SEQ[i][1]);
            ExitCriticalSection();
            show(s ? "4w" : "2w", SEQ[i][0], SEQ[i][1], v);
        }
    printf("\ncpu/icache-iblksz1: Done.\n");
    for (;;) VSync(0);
}
