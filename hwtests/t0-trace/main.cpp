/*
 * timer/t0-trace - hwtests/t0-edges line by line: which sync setting does the old CPU's Timer 0 obey on each line behind ONE write to MODE, and which part of the loop makes it change? (2026-12-26, the clock-map
 * session, AngryEmpath's project.)
 *
 * WHY. On the SCPH-1000 and both 1001s t0-edges' cases on the dot clock begin with the setting of before and change later, with no write to MODE; three tests built from single accesses never saw it (t0-later, 2, 3).
 *
 * WHAT. t0-edges' own loop (a pause of chance, a wait for Timer 1's tick, Timer 0 and Timer 2 read into two arrays for a line, then the search for edges), 320 wide, its order of modes. A line's letter: - no edge (free),
 * p stops and resumes (mode 0), r reset alone (mode 1), c reset and stop (mode 2), ? else; printed as runs, a / where a frame ends. Variants, each over the same four modes:
 *   A as it is.  B the write, then 3 frames of nothing but a cached loop, then A's lines.  C as A, but MODE goes to the system clock and back to the mode before right in front of the write.
 *   D as A, Timer 1 on the system clock but for the lines' own waits (they are timed by Timer 2).  E as A without the pause of chance and with the search kept to every 8th line.
 * EVERY WAIT HAS A LIMIT. No assertions - compare against your emulator. THE RULE: run it here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT   0x1F801070u
#define GP1      0x1F801814u
#define T0_COUNT 0x1F801100u
#define T0_MODE  0x1F801104u
#define T1_COUNT 0x1F801110u
#define T1_MODE  0x1F801114u
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u

static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }

static bool edge(uint32_t* at) {
    write32(I_STAT, ~1u);
    const uint32_t w0 = now();
    while (!(read32(I_STAT) & 1)) if (now() - w0 > 1200000u) return false;
    *at = now();
    write32(I_STAT, ~1u);
    return true;
}

#define FRAMES 3
#define LINES 120
#define NS 400
static uint16_t sz[NS], st[NS];
static uint32_t rng = 1;
static volatile uint16_t* const t0 = (volatile uint16_t*)T0_COUNT;
static volatile uint16_t* const t1 = (volatile uint16_t*)T1_COUNT;
static volatile uint16_t* const t2 = (volatile uint16_t*)T2_COUNT;

static char what(int n) {   /* the edges in the kept samples, as t0-edges finds them on the dot clock */
    bool counting = true; int rs = 0, sp = 0, rm = 0;
    for (int i = 1; i < n; i++) {
        const uint16_t pz = sz[i - 1], z = sz[i];
        if (z < pz) { if (pz < 0xF000u) rs++; counting = true; continue; }
        const int32_t dz = (int32_t)(uint16_t)(z - pz);
        if (counting && dz <= 0) { sp++; counting = false; } else if (!counting && dz > 0) { rm++; counting = true; }
    }
    return !rs && !sp ? '-' : !rs && sp ? 'p' : rs == 1 && !sp ? 'r' : rs == 1 ? 'c' : '?';
}
static char seen[3 * 120];
static void measure(char v, uint16_t before, uint16_t mode) {
    uint32_t irq; int lone = 0;
    if (v == 'C') { write16(T0_MODE, 0); write16(T0_MODE, 0); write16(T0_MODE, before); }
    if (v == 'D') write16(T1_MODE, 0); 
    write16(T0_MODE, mode);
    if (v == 'B') { const uint32_t w = now(); for (int i = 0; i < 400000 && now() - w < 3u * 566107u; i++) {} } else for (int i = 0; i < 2; i++) edge(&irq);
    for (int f = 0; f < 3; f++) {
        if (!edge(&irq)) { printf(" no VBlank IRQ\n"); return; }
        while (now() - irq < 40u * 2153u) {}
        for (int l = 0; l < 120; l++) {
            rng = rng * 1103515245u + 12345u;
            if (v != 'E') for (volatile uint32_t d = (rng >> 16) & 31; d; d--) {}
            if (v == 'D') { const uint32_t w = now(); while (now() - w < 700u) {} }
            else { const uint16_t c0 = *t1; uint32_t guard = 0; while (*t1 == c0) if (++guard > 4000u) break; if (guard > 4000u) lone++; }
            const uint16_t a = *t2; int n = 0;
            for (;;) { const uint16_t z = *t0; const uint16_t t = *t2; if (n < NS) { sz[n] = z; st[n] = (uint16_t)(t - a); n++; } if ((uint16_t)(t - a) > 2200u || n >= NS) break; }
            seen[f * 120 + l] = v == 'E' && (l & 7) ? 0 : what(n);
        }
        lastT = read16(T2_COUNT);
    }
    if (v == 'D') write16(T1_MODE, 0x0100);
    printf("  %c %04x over %04x:", v, mode, before);
    for (int f = 0; f < 3; f++) { char c = 0; int r = 0; for (int l = 0; l <= 120; l++) { const char x = l < 120 ? seen[f * 120 + l] : 1; if (!x) { r++; continue; } if (x != c) { if (c) printf(" %c%d", c, r); c = x; r = 0; } r++; } if (f < 2) printf(" /"); }
    if (lone) printf("  (%d waits timed out)", lone); printf("\n");
}
static void range(uint32_t x1, uint32_t x2) { write32(GP1, 0x06000000u | (x2 << 12) | x1); }

int main() {
    printf("\ntimer/t0-trace\n");
    printf("Which sync setting Timer 0 obeys on each of 3 x 120 lines behind one write to MODE. No assertions.\n\n");
    const uint32_t st0 = read32(GP1);
    EnterCriticalSection();
    const uint16_t m0 = read16(T0_MODE), m1 = read16(T1_MODE), m2 = read16(T2_MODE);
    write16(T2_MODE, 0x0000);
    lastT = read16(T2_COUNT); clk = 0;
    write16(T1_MODE, 0x0100);
    printf("  found: GPUSTAT %08x\n", (unsigned)st0);
    write32(GP1, 0x03000000u);
    write32(GP1, 0x07000000u | (0x100u << 10) | 0x010u);
    write32(GP1, 0x08000001u); range(0x260, 0xC60);
    static const uint16_t modes[5] = { 0x0100, 0x0101, 0x0103, 0x0105, 0x0100 };
    static const char V[] = "AABCDE";
    for (int v = 0; V[v]; v++) { write16(T0_MODE, 0); write16(T0_MODE, 0); write16(T0_MODE, 0x0100); for (int m = 1; m < 5; m++) measure(V[v], modes[m - 1], modes[m]); }
    const uint32_t gp08 = ((st0 >> 17) & 3) | (((st0 >> 19) & 1) << 2) | (((st0 >> 20) & 1) << 3) | (((st0 >> 21) & 1) << 4) |
                          (((st0 >> 22) & 1) << 5) | (((st0 >> 16) & 1) << 6) | (((st0 >> 14) & 1) << 7);
    range(0x260, 0xC60);
    write32(GP1, 0x08000000u | gp08);
    write32(GP1, 0x03000000u | ((st0 >> 23) & 1));
    write16(T0_MODE, m0);
    write16(T1_MODE, m1);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ntimer/t0-trace: Done.\n");
    for (;;) VSync(0);
}
