/*
 * bus/bus-coldslow - one slow-region read in COLD code against the same read warm, by its place in the line (2026-12-03, the dma-bus session;
 * the SCPH-7001 scoreboard r1, experiments/fuzz-all/scoreboard/r1/misses-bus-plan.md).
 *
 * WHY. The fuzzer's "bus" cases (a delay register or two written, then 2-10 slow reads: the CD, the SPU, the BIOS ROM, Expansion 1 and 2,
 * each followed by `nop; and rd, rd, zero` and 0-4 nops) read 40-100 cycles LONGER on the SCPH-7001 than on this core when the code is
 * cold, and within a few cycles warm (70 cases, five seeds, six runs each, every run alike). Fitted over the 70 cases, cold: about 1.4 cycles a
 * BIOS or Expansion 1 read, 0.9 an Expansion 2 read, 0.4 an SPU read, none a CD read; the delay registers' values explain none of it. So a slow
 * read and the line fills of cold code meet somewhere this core does not have them meet. This test takes one such read at a time.
 *
 * WHAT IT DOES. 32 small functions, each 16-byte aligned: W nops (W 0-3: the read at word W of the function's first line), the read
 * (`lbu t0, 0(a0)`, or `lhu` for the SPU), `nop`, `and t0, t0, zero` (the fuzz case's own shape), K nops (K 0, 1, 2, 4), 12 nops, `jr ra`.
 * a0 picks the region: RAM (a word in this program's data), the BIOS ROM (BFC00100h), Expansion 1 (BF000100h), the CD's index/status
 * (1F801800h), the SPU's SPUSTAT (1F801DAEh, lhu), Expansion 2 (1F802041h) - every delay register as the runner left it (the kernel's).
 * Each cell is timed on Timer 2 (the system clock) around the call: COLD after the BIOS's FlushCache (A(44h)), WARM right after the same
 * call made once before. Three passes. RAM is the reference: (region - RAM) at the same W and K is the read's own cost, the caller's cold
 * lines cancelling.
 *   C region W K  coldLo coldHi  warmLo warmHi      region: 0 RAM, 1 BIOS, 2 EXP1, 3 CD, 4 SPU, 5 EXP2
 * No assertions. THE RULE: run here first: `node hwtests/run.js bus-coldslow`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u

extern "C" void cs_flush();
__asm__(".set push\n.set noreorder\n.global cs_flush\ncs_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache

#define STR_(x) #x
#define STR(x) STR_(x)
#define SHOT(name, LD, W, K) __asm__(".set push\n.set noreorder\n.text\n.balign 16\n.global " #name "\n" #name ":\n" \
    ".rept " STR(W) "\n nop\n.endr\n " LD "\n nop\n and $t0, $t0, $zero\n.rept " STR(K) "\n nop\n.endr\n.rept 12\n nop\n.endr\n jr $ra\n nop\n.set pop\n"); \
    extern "C" void name(uint32_t a);
#define ROW(P, LD, W) SHOT(P##W##_0, LD, W, 0) SHOT(P##W##_1, LD, W, 1) SHOT(P##W##_2, LD, W, 2) SHOT(P##W##_4, LD, W, 4)
ROW(sb, "lbu $t0, 0($a0)", 0) ROW(sb, "lbu $t0, 0($a0)", 1) ROW(sb, "lbu $t0, 0($a0)", 2) ROW(sb, "lbu $t0, 0($a0)", 3)
ROW(sh, "lhu $t0, 0($a0)", 0) ROW(sh, "lhu $t0, 0($a0)", 1) ROW(sh, "lhu $t0, 0($a0)", 2) ROW(sh, "lhu $t0, 0($a0)", 3)

typedef void (*shot_t)(uint32_t);
static const shot_t SB[4][4] = { { sb0_0, sb0_1, sb0_2, sb0_4 }, { sb1_0, sb1_1, sb1_2, sb1_4 }, { sb2_0, sb2_1, sb2_2, sb2_4 }, { sb3_0, sb3_1, sb3_2, sb3_4 } };
static const shot_t SH[4][4] = { { sh0_0, sh0_1, sh0_2, sh0_4 }, { sh1_0, sh1_1, sh1_2, sh1_4 }, { sh2_0, sh2_1, sh2_2, sh2_4 }, { sh3_0, sh3_1, sh3_2, sh3_4 } };
static const int KS[4] = { 0, 1, 2, 4 };

static volatile uint32_t ramWord = 0x12345678u;

static uint32_t __attribute__((noinline)) timed(shot_t f, uint32_t a) {
    const uint16_t t0 = read16(T2_COUNT);
    f(a);
    const uint16_t t1 = read16(T2_COUNT);
    return (uint16_t)(t1 - t0);
}

int main() {
    printf("\nbus/bus-coldslow\n");
    printf("One slow-region read in cold and warm code by its place in the line: C region W K coldLo coldHi warmLo warmHi (Timer 2 around the call). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t ADDR[6] = { (uint32_t)&ramWord, 0xBFC00100u, 0xBF000100u, 0x1F801800u, 0x1F801DAEu, 0x1F802041u };
    for (int r = 0; r < 6; r++) {
        for (int w = 0; w < 4; w++) for (int ki = 0; ki < 4; ki++) {
            const shot_t f = r == 4 ? SH[w][ki] : SB[w][ki];
            uint32_t cl = 0xFFFF, ch = 0, wl = 0xFFFF, wh = 0;
            for (int p = 0; p < 3; p++) {
                cs_flush();
                const uint32_t c = timed(f, ADDR[r]);
                f(ADDR[r]);
                const uint32_t v = timed(f, ADDR[r]);
                if (c < cl) cl = c; if (c > ch) ch = c; if (v < wl) wl = v; if (v > wh) wh = v;
            }
            printf("C %d %d %d %u %u %u %u\n", r, w, KS[ki], (unsigned)cl, (unsigned)ch, (unsigned)wl, (unsigned)wh);
        }
    }
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\nbus/bus-coldslow: Done.\n");
    for (;;) VSync(0);
}
