/*
 * gpu/gpu-copy-take - how many words of the NEXT command does the GPU take off its FIFO while a VRAM-to-VRAM copy runs, by command
 * and by how soon they come? (2026-12-26, GPU timing 2; the graphics chapter's finding 17)
 *
 * WHY. Two console results count it two ways. fifo-burst: 128 words of dots (68h) stored right behind a 256x128 copy leave 9 dots on
 * every console, which needs at least one word taken off the 16-word ring (its 5-bit count: none taken leaves 0). nugget's gpu-nop:
 * 64 words of 60h a few stores behind a 512x256 copy leave the GPU ready, which needs none taken (else a rectangle waits for a word for
 * ever). Either it goes by the command, or by the time: words that come before the copy has begun to run. This separates them.
 *
 * WHAT IT DOES. Per row: the area (0,256)-(127,319) filled 2108h; a front F - 0 a GP0(80h) copy of 256x128, 1 a GP0(02h) fill of
 * 256x128 (the control: 2 words of a fill, 1 of a dot, 2 of a rectangle are taken behind one) - its last word, N nops (0 2 6 20 64), then
 * one command X, then dots GP0(68h) and, where T is odd against them, one GP0(00h), T words in all (15 to 20). The last word of the front
 * and X's first three come from registers, back to back; the rest from a cached loop. Then 100,000 cycles, GP1(01h), the area read back.
 *   X  0 a dot 68h (2 words)   1 a flat rectangle 60h, 8x8 (3)   2 a line 40h (3)   3 a flat triangle 20h (4)   4 a fill 02h, 16x8 (3)
 *      5 a copy 80h, 8x8 (4)   6 GP0(E1h) (1)   7 GP0(00h) (1)   8 a raw sprite 65h, 8x8 (4)
 *
 * READ IT LIKE THIS. R F N X T x dots stuck: x the pixels X drew, dots a bit for each dot found (bit 0 the first), stuck GPUSTAT bit 26
 * clear at the end. Whole while T <= 16 + the words taken early; one word more writes over the oldest word still in the ring. So the
 * largest whole T less 16 is the count. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-copy-take --emu`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define GP0 0x1F801810u
#define GP1 0x1F801814u

static void waitT2(uint32_t n) { while (n) { const uint32_t c = n > 30000 ? 30000 : n; const uint16_t s = read16(T2_COUNT); while ((uint16_t)(read16(T2_COUNT) - s) < c) {} n -= c; } }
static void gpuIdle() { for (int i = 0; i < 400000 && (read32(GP1) & 0x14000000u) != 0x14000000u; i++) {} }
static void fill(uint32_t c, uint32_t x, uint32_t y, uint32_t w, uint32_t h) { write32(GP0, 0x02000000u | c); write32(GP0, (y << 16) | x); write32(GP0, (h << 16) | w); }

/* a0 GP0, a1 the front's last word, a2 the words of X and what follows, a3 how many (at least 4) */
#define FIRE(N) __asm__(".set push\n.set noreorder\n.text\n.align 4\n.global fire" #N "\nfire" #N ":\n" \
    "  lw $t1, 0($a2)\n  lw $t2, 4($a2)\n  lw $t3, 8($a2)\n  addiu $a3, $a3, -3\n  addiu $a2, $a2, 12\n  nop\n  nop\n" \
    "  sw $a1, 0($a0)\n  .rept " #N "\n  nop\n  .endr\n  sw $t1, 0($a0)\n  sw $t2, 0($a0)\n  sw $t3, 0($a0)\n" \
    "1:\n  lw $t0, 0($a2)\n  addiu $a3, $a3, -1\n  sw $t0, 0($a0)\n  bgtz $a3, 1b\n  addiu $a2, $a2, 4\n  jr $ra\n  nop\n.set pop\n"); \
    extern "C" void fire##N(uint32_t gp0, uint32_t last, const uint32_t *w, int n);
FIRE(0) FIRE(2) FIRE(6) FIRE(20) FIRE(64)
typedef void (*Fire)(uint32_t, uint32_t, const uint32_t *, int);
static const Fire FIRES[5] = { fire0, fire2, fire6, fire20, fire64 };
static const int NS[5] = { 0, 2, 6, 20, 64 };
static uint32_t w[32], sink[4];

static int command(int x) {
    const uint32_t at = 256u << 16;
    switch (x) {
        case 0: w[0] = 0x68FFFFFFu; w[1] = at; return 2;
        case 1: w[0] = 0x60FFFFFFu; w[1] = at; w[2] = 0x00080008u; return 3;
        case 2: w[0] = 0x40FFFFFFu; w[1] = at; w[2] = at | 7u; return 3;
        case 3: w[0] = 0x20FFFFFFu; w[1] = at; w[2] = at | 8u; w[3] = (264u << 16); return 4;
        case 4: w[0] = 0x02FFFFFFu; w[1] = at; w[2] = 0x00080010u; return 3;
        case 5: w[0] = 0x80000000u; w[1] = (400u << 16) | 256u; w[2] = at; w[3] = 0x00080008u; return 4;
        case 6: w[0] = 0xE1000012u | 0x400u; return 1;
        case 7: w[0] = 0; return 1;
        default: w[0] = 0x65808080u; w[1] = at; w[2] = 0; w[3] = 0x00080008u; return 4;
    }
}

static void row(int f, int ni, int x, int t) {
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    write32(GP0, 0xE1000100u | 0x400u | 0x4u); write32(GP0, 0xE2000000u); write32(GP0, 0xE3000000u); write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u); write32(GP0, 0xE6000000u);          /* the texture page: 15 bits at (256,0) */
    fill(0x404040u, 0, 256, 128, 64); fill(0xF8F8F8u, 256, 0, 16, 16); fill(0xF8F8F8u, 256, 400, 16, 16);
    gpuIdle();
    int n = command(x), d = 0;
    while (n + 2 <= t) { w[n++] = 0x680000F8u; w[n++] = (300u << 16) | (32u + 4u * (uint32_t)d++); }
    if (n < t) w[n++] = 0;
    FIRES[ni]((uint32_t)&sink[0], 0, w, t);                        /* its code and the words, cached or not, once on RAM */
    uint32_t last;
    if (f == 0) { write32(GP0, 0x80000000u); write32(GP0, 512u); write32(GP0, (256u << 16) | 512u); last = (128u << 16) | 256u; }
    else { write32(GP0, 0x02000000u); write32(GP0, 512u); last = (128u << 16) | 256u; }
    FIRES[ni](GP0, last, w, t);
    waitT2(100000);
    const int stuck = (read32(GP1) & 0x04000000u) ? 0 : 1;
    write32(GP1, 0x01000000u);
    waitT2(2000);
    gpuIdle();
    write32(GP0, 0xC0000000u); write32(GP0, 256u << 16); write32(GP0, (64u << 16) | 128u);
    for (int i = 0; i < 400000 && !(read32(GP1) & (1u << 27)); i++) {}
    uint32_t px = 0, dots = 0;
    for (int j = 0; j < 64 * 64; j++) {
        const uint32_t v = read32(GP0); const int y = j >> 6, xx = (j & 63) * 2;
        for (int k = 0; k < 2; k++) { const uint32_t p = (k ? v >> 16 : v) & 0x7FFFu; if (y < 32) { if (p != 0x2108u) px++; } else if (y == 44 && p == 0x001Fu && xx + k >= 32 && !((xx + k) & 3)) dots |= 1u << ((xx + k - 32) >> 2); }
    }
    printf("R %d %d %d %d %u %03x %d\n", f, NS[ni], x, t, (unsigned)px, (unsigned)dots, stuck);
}

int main() {
    printf("\ngpu/gpu-copy-take\n");
    printf("R F N X T x dots stuck: F 0 a 256x128 copy, 1 a 256x128 fill; N nops; command X (0 dot 1 rect 60h 2 line 3 triangle 4 fill 5 copy\n");
    printf("6 E1h 7 NOP 8 sprite 65h), then dots, T words in all; x its pixels, dots a bit each, stuck = bit 26 clear at the end. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(GP1, 0x03000001u);
    for (int f = 0; f < 2; f++) for (int ni = 0; ni < 5; ni++) for (int x = 0; x < 9; x++) for (int t = 15; t <= 20; t++) row(f, ni, x, t);
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-copy-take: Done.\n");
    for (;;) VSync(0);
}
