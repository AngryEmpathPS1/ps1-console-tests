/*
 * gpu/gpu-copy-take2 - gpu-copy-take with every kind of drawing in front and every kind of command behind, and enough words to see a whole
 * polygon taken (2026-12-26, GPU timing 2).
 *
 * WHY. gpu-copy-take on the SCPH-1001, 7001, 9001 and PSone, all alike: behind a copy the GPU takes what it takes behind a fill, at every
 * delay - and a line (3) and a triangle (4 or more, the test's end) as well, where this core takes no word of either. gpu-fifo-cpuover3 has
 * a poly-line lose its place behind a QUAD at 16 words. So: does a polygon go whole into the set-up stage while a rectangle, a fill or a copy
 * draws, and not while another polygon does? And nugget's gpu-nop: 64 words of GP0(60h) behind a copy, which by this must leave the GPU
 * waiting for a word (S rows).
 *
 * WHAT IT DOES. gpu-copy-take's rows. Fronts F: 0 a copy 256x128, 1 a fill 256x128, 2 a flat rectangle 60h 256x128, 3 a raw sprite 65h
 * 256x128, 4 a flat triangle 20h of 256x128, 5 a slow line 40h (1,000 pixels) - all at (512,0), outside the area read. N 0 and 64. Commands X:
 *   0 dot 68h (2)  1 rect 60h (3)  2 line 40h (3)  3 tri 20h (4)  4 quad 28h (5)  5 gouraud tri 30h (6)  6 textured tri 25h (7)
 *   7 gouraud textured quad 3Dh (12)  8 poly-line 48h, 3 corners and its end (5)  9 gouraud line 50h (4)
 * then dots to T words, T 16 to 31. S rows: 60 to 68 words of one command word alone (60000000h, 68000000h, 00000000h) behind a copy.
 *
 * READ IT LIKE THIS. R F N X T x dots stuck as gpu-copy-take (up to 16 dots). S op M stuck. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js gpu-copy-take2 --emu`.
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
FIRE(0) FIRE(64)
typedef void (*Fire)(uint32_t, uint32_t, const uint32_t *, int);
static const Fire FIRES[2] = { fire0, fire64 };
static const int NS[2] = { 0, 64 };
static uint32_t w[72], sink[4];

static int command(int x) {
    const uint32_t at = 256u << 16;
    switch (x) {
        case 0: w[0] = 0x68FFFFFFu; w[1] = at; return 2;
        case 1: w[0] = 0x60FFFFFFu; w[1] = at; w[2] = 0x00080008u; return 3;
        case 2: w[0] = 0x40FFFFFFu; w[1] = at; w[2] = at | 7u; return 3;
        case 3: w[0] = 0x20FFFFFFu; w[1] = at; w[2] = at | 8u; w[3] = 264u << 16; return 4;
        case 4: w[0] = 0x28FFFFFFu; w[1] = at; w[2] = at | 8u; w[3] = 264u << 16; w[4] = (264u << 16) | 8u; return 5;
        case 5: w[0] = 0x30FFFFFFu; w[1] = at; w[2] = 0xFFFFFFu; w[3] = at | 8u; w[4] = 0xFFFFFFu; w[5] = 264u << 16; return 6;
        case 6: w[0] = 0x25808080u; w[1] = at; w[2] = 0; w[3] = at | 8u; w[4] = (0x104u << 16) | 8u; w[5] = 264u << 16; w[6] = 0x0800u; return 7;
        case 7: w[0] = 0x3D808080u; w[1] = at; w[2] = 0; w[3] = 0x808080u; w[4] = at | 8u; w[5] = (0x104u << 16) | 8u; w[6] = 0x808080u; w[7] = 264u << 16; w[8] = 0x0800u;
                w[9] = 0x808080u; w[10] = (264u << 16) | 8u; w[11] = 0x0808u; return 12;
        case 8: w[0] = 0x48FFFFFFu; w[1] = at; w[2] = at | 7u; w[3] = (263u << 16) | 7u; w[4] = 0x55555555u; return 5;
        default: w[0] = 0x50FFFFFFu; w[1] = at; w[2] = 0xFFFFFFu; w[3] = at | 7u; return 4;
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
    last = (128u << 16) | 256u;
    if (f == 0) { write32(GP0, 0x80000000u); write32(GP0, 512u); write32(GP0, (256u << 16) | 512u); }
    else if (f == 1) { write32(GP0, 0x02000000u); write32(GP0, 512u); }
    else if (f == 2) { write32(GP0, 0x60000000u); write32(GP0, 512u); }
    else if (f == 3) { write32(GP0, 0x65808080u); write32(GP0, 512u); write32(GP0, 0u); }
    else if (f == 4) { write32(GP0, 0x20000000u); write32(GP0, 512u); write32(GP0, 768u); last = (128u << 16) | 512u; }
    else { write32(GP0, 0x40000000u); write32(GP0, 0u); last = (200u << 16) | 1000u; }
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
        for (int k = 0; k < 2; k++) { const uint32_t p = (k ? v >> 16 : v) & 0x7FFFu; if (y < 32) { if (p != 0x2108u) px++; } else if (y == 44 && p == 0x001Fu && xx + k >= 32 && !((xx + k) & 3) && xx + k < 96) dots |= 1u << ((xx + k - 32) >> 2); }
    }
    printf("R %d %d %d %d %u %x %d\n", f, NS[ni], x, t, (unsigned)px, (unsigned)dots, stuck);
}

static void same(uint32_t op, int m) {                               /* m words of one command word behind a 512 x 256 copy (nugget's gpu-nop: 64) */
    gpuIdle();
    write32(GP1, 0x01000000u); write32(GP1, 0x04000000u);
    for (int i = 0; i < m; i++) w[i] = op;
    fire64((uint32_t)&sink[0], 0, w, m);
    write32(GP0, 0x80000000u); write32(GP0, 0u); write32(GP0, 256u << 16);
    fire64(GP0, (256u << 16) | 512u, w, m);
    waitT2(400000);
    printf("S %02x %d %d\n", (unsigned)(op >> 24), m, (read32(GP1) & 0x04000000u) ? 0 : 1);
    write32(GP1, 0x01000000u);
}

int main() {
    printf("\ngpu/gpu-copy-take2\n");
    printf("R F N X T x dots stuck: front F (0 copy 1 fill 2 rect 60h 3 sprite 65h 4 triangle 5 line); N nops; command X (0 dot 1 rect\n");
    printf("2 line 3 tri 4 quad 5 gouraud tri 6 textured tri 7 3Dh quad 8 poly-line 9 gouraud line), then dots, T words in all; x its pixels, dots a bit\n");
    printf("each, stuck = bit 26 clear at the end. S op M stuck: M words of op alone behind a 512x256 copy. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    write32(GP1, 0x03000001u);
    for (int f = 0; f < 6; f++) for (int ni = 0; ni < 2; ni++) for (int x = 0; x < 10; x++) for (int t = 16; t <= 31; t++) row(f, ni, x, t);
    static const uint32_t OPS[3] = { 0x60000000u, 0x68000000u, 0x00000000u };
    for (int o = 0; o < 3; o++) for (int m = 60; m <= 68; m++) same(OPS[o], m);
    gpuIdle();
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ngpu/gpu-copy-take2: Done.\n");
    for (;;) VSync(0);
}
