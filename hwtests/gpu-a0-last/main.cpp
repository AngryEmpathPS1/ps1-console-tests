/*
 * gpu/gpu-a0-last - the fuzz cases whose last drawing command the console never draws: is it lost, or still waiting when the host's
 * GP1(01h) comes? (the GPU session, 2026-12-07; the SCPH-7001 scoreboard r3-408)
 *
 * WHY. The console fuzzer's r3-408 on the SCPH-7001: of 21 cases with a CPU-fed GP0(A0h) and a polygon after it, 20 read VRAM
 * differently from this core (27 of 67 cases with polygons and no A0h); with a GP1 write in the case too, 26 of 28. Shrunk:
 *   900011-0   an A0h (6 x 3, nine words) and a gouraud-textured triangle: the console's VRAM holds the A0h's pixels and NOTHING of
 *              the triangle, no junk either; this core draws it whole (379 words)
 *   900012-53  an A0h (2 x 1, one word), a 1 x 1 C0h and two GPUREAD reads, a flat quad: the A0h's two pixels, no quad (811 words)
 *   900012-53 unshrunk: its first quad drawn, the fill right behind it (then a GP1(02h)) missing
 * Each time the command lost is the last drawing command before a GP1 write - the host's own GP1(01h) after its wait for GPUSTAT
 * bit 26, or the case's GP1(02h). So: is it never taken, or does the console's bit 26 say ready while it still waits?
 *
 * WHAT IT DOES. Seven programs, each the fuzz case's own instruction words (cases.h, generated from the shrinks: $s1 the I/O base,
 * lui/ori/sw a word), in the fuzz host's drawing state - the area (0,256)-(127,319), offset (0,256), E1 12h - after its own resets
 * (GP1(01h), GP0(01h), GP0(03h) 0, GP1(04h) 0), the texture region (128,256) 128 x 64 filled with 2218h (the host fills it from
 * its seed; zeros would leave every texel transparent) and the area with 2108h. Then one of three ends:
 *   e 0  the host's: GPUSTAT bit 26 polled (at most 100,000 reads), then GP1(01h) and GP1(04h)
 *   e 1  20,000 cycles (Timer 2), then GP1(01h) and GP1(04h)
 *   e 2  20,000 cycles and no reset
 * and after 20,000 cycles more and the GPU idle, the area read back by GP0(C0h). d 0 the display off (the host's even seeds), d 1 on
 * at the host's 320 x 240; m 0 the code's cache lines in (a pass on RAM words first), m 1 fetched again (FlushCache: the host's cold
 * pass). Two passes of all 84 rows.
 *
 * READ IT LIKE THIS. R d m p e n st polls hash: n the halfwords of the area that are not 2108h (P0's A0h writes 18, P2's 2; the
 * rest is drawing), st GPUSTAT read right after the program's last store, polls e 0's reads of bit 26 (0 if set at once), hash the
 * area's FNV-1a. If e 1 draws what e 0 does not, the command was waiting; if e 2 draws more than e 1, it waited for the next word.
 * No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-a0-last.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include "cases.h"

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define FILLC 0x00404040u   /* 2108h */
#define TEXC  0x00C08040u   /* 2218h: every texel of the region (128,256)-(255,319) drawable (the host fills it from its seed) */

static uint32_t code[160] __attribute__((aligned(16)));
static volatile uint32_t dummy[0x220] __attribute__((aligned(16)));   /* the warm-up pass's stores and loads reach offset 814h */
static void __attribute__((noinline)) biosFlushCache() { __asm__ volatile("li $9, 0x44\nli $8, 0xA0\njalr $8\nnop\n" : : : "$2", "$3", "$4", "$5", "$6", "$7", "$8", "$9", "$10", "$11", "$12", "$13", "$14", "$15", "$24", "$25", "$31", "memory"); }
static void waitT2(uint32_t n) { const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < n) {} }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
/* the program in code[] with $s1 = base, as the fuzz host's wrapper runs a case; every register a case may write is saved */
static void __attribute__((noinline)) run(uint32_t base) {
    __asm__ volatile(".set push\n.set noreorder\n.set noat\nmove $17, %0\njalr %1\nnop\n.set pop\n"
        : : "r"(base), "r"(code) : "$1", "$2", "$3", "$6", "$8", "$11", "$12", "$16", "$17", "$18", "$19", "$20", "$21", "$22", "$23", "$24", "$25", "$31", "memory");
}
static uint32_t fnv(uint32_t h, uint32_t w) { for (int i = 0; i < 4; i++) { h ^= (w >> (8 * i)) & 0xFF; h *= 16777619u; } return h; }

static void display(int on, uint32_t pal) {
    if (on) {
        write32(GP1, 0x05000000u);
        write32(GP1, 0x06000000u | (0xC60u << 12) | 0x260u);
        write32(GP1, pal ? (0x07000000u | (0x113u << 10) | 0x23u) : (0x07000000u | (0x100u << 10) | 0x10u));
        write32(GP1, 0x08000001u | (pal << 3));
        write32(GP1, 0x03000000u);
    } else {
        write32(GP1, 0x03000001u);
        write32(GP1, 0x08000000u | (pal << 3));
    }
}

static void one(int d, int m, int p, int e) {
    /* the fuzz host's wrapper resets, then its setupCase: the drawing state and the area filled */
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP0, 0x01000000u); write32(GP0, 0x03000000u); write32(GP1, 0x04000000u);
    gpuIdle();
    write32(GP0, 0xE1000012u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u | (256u << 10));
    write32(GP0, 0xE4000000u | (319u << 10) | 127u); write32(GP0, 0xE5000000u | (256u << 11)); write32(GP0, 0xE6000000u);
    gpuIdle();
    write32(GP0, 0x02000000u | TEXC); write32(GP0, (256u << 16) | 128u); write32(GP0, (64u << 16) | 128u);   /* the texture region */
    write32(GP0, 0x02000000u | FILLC); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    gpuIdle();
    run((uint32_t)&dummy[0]);                                   /* the same instructions on RAM words: their cache lines are in */
    if (m) biosFlushCache();                                     /* ... or out again */
    waitT2(2000);
    run(0x1F801000u);
    const uint32_t st = read32(GP1);
    uint32_t polls = 0;
    if (e == 0) { while (polls < 100000 && !(read32(GP1) & 0x04000000u)) polls++; write32(GP1, 0x01000000u); write32(GP1, 0x04000000u); }
    else if (e == 1) { waitT2(20000); write32(GP1, 0x01000000u); write32(GP1, 0x04000000u); }
    else waitT2(20000);
    waitT2(20000);
    gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    uint32_t n = 0, h = 2166136261u;
    for (int j = 0; j < 64 * 64; j++) {
        const uint32_t v = read32(GP0); h = fnv(h, v);
        if ((v & 0xFFFF) != 0x2108u) n++;
        if ((v >> 16) != 0x2108u) n++;
    }
    printf("R %d %d %d %d %u %08x %u %08x\n", d, m, p, e, (unsigned)n, (unsigned)st, (unsigned)polls, (unsigned)h);
}

int main() {
    printf("\ngpu/gpu-a0-last\n");
    printf("R d m p e n st polls hash: program p (the fuzz cases' own words) in the fuzz host's drawing state, then e 0 GPUSTAT bit 26\n");
    printf("polled and GP1(01h) (the host's), e 1 20,000 cycles and GP1(01h), e 2 20,000 cycles and no reset; n the area's halfwords\n");
    printf("that are not the fill's 2108h, st GPUSTAT after the last store, polls e 0's bit 26 reads, hash the area. d display on,\n");
    printf("m 1 the code fetched again (FlushCache). No assertions.\n");
    for (int p = 0; p < NPROG; p++) printf("P%d %s\n", p, progname[p]);
    printf("\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    const uint32_t pal = (read32(GP1) >> 20) & 1u;
    for (int pass = 0; pass < 2; pass++) for (int d = 0; d < 2; d++) {
        display(d, pal);
        for (int p = 0; p < NPROG; p++) {
            for (uint32_t i = 0; i < progn[p]; i++) code[i] = progs[p][i];
            code[progn[p]] = 0x03E00008u; code[progn[p] + 1] = 0;   /* jr $ra; nop */
            biosFlushCache();                                        /* the new words, not the last program's lines */
            for (int m = 0; m < 2; m++) for (int e = 0; e < 3; e++) one(d, m, p, e);
        }
    }
    gpuIdle();
    display(0, pal);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-a0-last: Done.\n");
    for (;;) VSync(0);
}
