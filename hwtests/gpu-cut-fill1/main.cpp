/*
 * gpu/gpu-cut-fill1 - GP1(01h) in a GP0(02h) fill's first ~260 cycles: what a reset keeps of a fill it finds drawing, with and without the
 * scan-out (the GPU session, 2026-12-08; gpu-abort's FILL residue).
 *
 * WHY. hwtests/gpu-abort's 256 x 256 fill, reset N cycles after its last word, keeps on the new-GPU consoles 256 px at N 0, 912 at 64,
 * 1,680 at 128, 3,024 at 256 - every count a multiple of 16, the row it stops in kept in part, the SCPH-7001 / 7501 / 9001 / PSone runs
 * within 16 px of each other. This core (abortFill) takes back whole rows over the fill's busy span: 0, 512, 1,280, 2,560 (5,168 px off
 * at N 0..4,096). gpu-abort's Timer 2 at the system clock / 8 and its 256-row fill cannot part the fill's start from its row rate, nor
 * the scan-out's fetches from either.
 *
 * WHAT IT DOES. A 256 x 64 area at (512,256) filled with a sentinel; then, in one piece of code with the instruction cache warmed by a dry
 * run: Timer 2 (system clock) read, the fill's last word stored, N nops, GP1(01h) stored, Timer 2 read. Printed per row: P the case, N, t
 * (Timer 2 across them), n the pixels not the sentinel, h an FNV-1a hash of the area's 8,192 words.
 *   V16   a 16 x 64 fill at (512,256), started in vertical blanking (I_STAT.0 seen set; no scan-out fetch)
 *   V64   64 x 64, in vertical blanking
 *   V256  256 x 32, in vertical blanking
 *   A256  256 x 32, in the displayed lines (a fixed wait after blanking began: the scan-out fetching as it goes)
 * N 0, 4 .. 252 nops. No assertions.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/gpu-cut-fill1.exe --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define I_STAT   0x1F801070u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define SENT 0x7C1Fu

/* cutAt(last, skip): read Timer 2, store last to GP0, run (256 - skip) nops, store GP1(01h), read Timer 2; returns the difference. */
extern "C" uint32_t cutAt(uint32_t last, uint32_t skip);
__asm__(
    ".section .text\n .global cutAt\n .type cutAt, @function\n .set noreorder\n .set noat\n"
    "cutAt:\n"
    " la $t2, 1f\n"
    " sll $a1, $a1, 2\n"
    " addu $t2, $t2, $a1\n"
    " lui $t8, 0x1F80\n"
    " lui $t3, 0x0100\n"
    " lhu $t0, 0x1120($t8)\n"
    " sw $a0, 0x1810($t8)\n"
    " jr $t2\n"
    " nop\n"
    "1:\n .rept 256\n nop\n .endr\n"
    " sw $t3, 0x1814($t8)\n"
    " lhu $t1, 0x1120($t8)\n"
    " nop\n"
    " subu $v0, $t1, $t0\n"
    " jr $ra\n"
    " andi $v0, $v0, 0xFFFF\n"
    " .set at\n .set reorder\n");

static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void settle(int n) { for (volatile int i = 0; i < n; i++) {} }

/* I_STAT.0 (vertical blanking) cleared, then seen set again: blanking has just begun. Bounded (rule 1: every wait has a timeout). */
static int lastWait;   /* the polls the last waitVbl took: printed per case (W), the proof it waited */
static void waitVbl() {
    write16(I_STAT, (uint16_t)~1u);
    int i = 0;
    for (; i < 2000000 && !(read16(I_STAT) & 1u); i++) {}
    lastWait = i;
}

static void prep() {
    write32(GP1, 0x01000000u); settle(100); gpuIdle();
    write32(GP0, 0xE1000000u | (1u << 10));                       /* drawing to the display allowed, no dither */
    write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);
    write32(GP0, 0x02FF00FFu); write32(GP0, (256u << 16) | 512u); write32(GP0, (64u << 16) | 256u);   /* the area: sentinel magenta */
    gpuIdle();
}
static void readArea(uint32_t *n, uint32_t *h) {
    settle(20000); gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, (256u << 16) | 512u); write32(GP0, (64u << 16) | 256u);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    uint32_t c = 0, f = 2166136261u;
    for (int j = 0; j < 256 * 64 / 2; j++) {
        const uint32_t v = read32(GP0);
        if ((v & 0x7FFF) != SENT) c++;
        if (((v >> 16) & 0x7FFF) != SENT) c++;
        f = (f ^ v) * 16777619u;
    }
    *n = c; *h = f;
}

enum { V16, V64, V256, A256, NP };
static const char *NAMES[NP] = { "V16", "V64", "V256", "A256" };
static const uint32_t SIZE[NP] = { (64u << 16) | 16u, (64u << 16) | 64u, (32u << 16) | 256u, (32u << 16) | 256u };
/* the fill's words but its last (green); returns the last */
static uint32_t sendButLast(int p) { write32(GP0, 0x0200FF00u); write32(GP0, (256u << 16) | 512u); return SIZE[p]; }
static void place(int p) { waitVbl(); if (p == A256) settle(6000); }   /* A256: into the displayed lines */

int main() {
    printf("\ngpu/gpu-cut-fill1\n");
    printf("R P N t n h: GP1(01h) N nops after a fill's last word; t Timer 2 (system clock) across them; n pixels kept of the 256 x 64\n");
    printf("area at (512,256), h its FNV-1a. V16 V64 V256 in vertical blanking, A256 in the displayed lines. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);   /* system clock, free running */
    for (int p = 0; p < NP; p++) {
        for (int N = 0; N <= 252; N += 4) {
            place(p);
            prep();
            cutAt(0, 256 - N);   /* the dry run: GP0(00h), the same nops, GP1(01h) - the instruction cache warmed */
            gpuIdle(); settle(200);
            const uint32_t last = sendButLast(p);
            const uint32_t t = cutAt(last, 256 - N);
            uint32_t n, h;
            readArea(&n, &h);
            printf("R %s %d %u %u %08x\n", NAMES[p], N, (unsigned)t, (unsigned)n, (unsigned)h);
        }
        uint32_t n, h;   /* the control: the fill whole */
        place(p); prep(); { const uint32_t last = sendButLast(p); write32(GP0, last); } readArea(&n, &h);
        printf("R %s whole - %u %08x\nW %s %d\n\n", NAMES[p], (unsigned)n, (unsigned)h, NAMES[p], lastWait);
    }
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("gpu/gpu-cut-fill1: Done.\n");
    for (;;) VSync(0);
}
