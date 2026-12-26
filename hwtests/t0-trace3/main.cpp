/*
 * timer/t0-trace3 - which part of t0-edges' search changes the old CPU's Timer 0 sync setting, with no write to MODE? (2026-12-26, the clock-map session, AngryEmpath's project.)
 *
 * WHY. t0-trace (t0-edges' loop, a search of its own) keeps one setting on all 360 lines in 72 cases of 72; t0-trace2 (t0-edges unchanged, one record a line) changes it in most cases, to and fro. What the first
 * lacks: for each edge found a multiplication and a division, and a store into an array.
 *
 * WHAT. The loop and the search of t0-edges, 320 wide, 360 lines a case, in variants: "both" as it is; "div" the division, its result thrown away; "store" a store without a division; "none" neither, the edges
 * only counted; "mult" the multiplication alone; "divs" no work for an edge, but 40 divisions a line behind the search. Printed as runs of <resets><stops><resumes> a line.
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
#define NE 1500
static uint16_t sz[NS], st[NS];
static int16_t ev[3][NE]; static int nev[3];
static uint32_t rng = 1;
static uint8_t seen[FRAMES * LINES]; static int nseen; static int32_t keep;
static volatile uint16_t* const t0 = (volatile uint16_t*)T0_COUNT;
static volatile uint16_t* const t1 = (volatile uint16_t*)T1_COUNT;
static volatile uint16_t* const t2 = (volatile uint16_t*)T2_COUNT;

enum { BOTH, DIV, STORE, NONE, MULT, DIVS };
static void put(int k, int32_t x) { if (x > -2000 && x < 4000 && nev[k] < NE) ev[k][nev[k]++] = (int16_t)x; }

/* V: which part of the work for an edge is done; cnt counts the edges */
#define EDGE(k, base, c, sgn) do { cnt[k]++; if (V == BOTH) put(k, (int32_t)(base) sgn (int32_t)(c) * cpc100 / 100); else if (V == DIV) { int32_t q = (int32_t)(c) * cpc100 / 100; __asm__ volatile("" : : "r"(q)); } \
    else if (V == STORE) put(k, (int32_t)(base)); else if (V == MULT) { int32_t q = (int32_t)(c) * cpc100; __asm__ volatile("" : : "r"(q)); } } while (0)
template <int V> static void measure(const char* name, uint16_t mode, int32_t cpc100) {
    const bool dot = (mode & 0x0100) != 0, rewrite = (mode & 7) == 7;
    nev[0] = nev[1] = nev[2] = 0; nseen = 0;
    write16(T0_MODE, mode);
    uint32_t irq; int lone = 0, lines = 0;
    for (int i = 0; i < 2; i++) edge(&irq);
    for (int f = 0; f < FRAMES; f++) {
        if (!edge(&irq)) { printf("  %-34s no VBlank IRQ\n", name); return; }
        while (now() - irq < 40u * 2153u) {}
        for (int l = 0; l < LINES; l++) {
            rng = rng * 1103515245u + 12345u;
            for (volatile uint32_t d = (rng >> 16) & 31; d; d--) {}
            const uint16_t c0 = *t1;
            uint32_t guard = 0;
            while (*t1 == c0) if (++guard > 4000u) break;
            const uint16_t a = *t2;
            if (guard > 4000u) { lone++; continue; }
            if (rewrite) write16(T0_MODE, mode);
            int n = 0;
            for (;;) { const uint16_t z = *t0; const uint16_t t = *t2; if (n < NS) { sz[n] = z; st[n] = (uint16_t)(t - a); n++; } if ((uint16_t)(t - a) > 2200u || n >= NS) break; }
            lines++; int cnt[3] = { 0, 0, 0 };
            /* A step is STILL when its count moved at most 1 (a count a cycle moves 8 or more in a step). A stop is a step that
             * counted less than its time, followed by a still step - so a read held up between the two timers (dz short of dt,
             * then long) is not one; a resume is a step that counts after a still one. A "reset" from F000h up is the wrap. */
            bool counting = true;
            for (int i = 1; i < n; i++) {
                const int32_t dt = (int32_t)(uint16_t)(st[i] - st[i - 1]);
                const uint16_t pz = sz[i - 1], z = sz[i];
                if (z < pz) { if (pz < 0xF000u) EDGE(0, st[i], z, -); counting = true; continue; }
                const int32_t dz = (int32_t)(uint16_t)(z - pz);
                const bool still = dz <= (dot ? 0 : 1);
                const bool short_ = dot ? still : dz < dt - 2;
                const bool nextStill = i + 1 < n && sz[i + 1] >= z && (int32_t)(uint16_t)(sz[i + 1] - z) <= (dot ? 0 : 1);
                if (counting && short_ && (still || nextStill)) { EDGE(1, st[i - 1], dz, +); counting = false; }
                else if (!counting && !still) { EDGE(2, st[i], dz, -); counting = true; }
            }
            if (V == DIVS) { int32_t q = (int32_t)rng; for (int i = 1; i <= 40; i++) { q = (q ^ i) / (i + 2); __asm__ volatile("" : "+r"(q)); } keep = q; }
            seen[nseen++] = (uint8_t)((cnt[0] > 5 ? 5 : cnt[0]) * 36 + (cnt[1] > 5 ? 5 : cnt[1]) * 6 + (cnt[2] > 5 ? 5 : cnt[2]));
        }
        lastT = read16(T2_COUNT);
    }
    printf("  %-6s %04x:", name, mode); for (int i = 0, k = 0, m = 0; i <= nseen; i++) if (i == nseen || seen[i] != seen[k]) { if (i > k && m++ < 14) printf(" %d%d%d x%d", seen[k] / 36, seen[k] / 6 % 6, seen[k] % 6, i - k); k = i; }
    if (lone) printf("  (%d waits timed out)", lone); printf("\n");
}
static void range(uint32_t x1, uint32_t x2) { write32(GP1, 0x06000000u | (x2 << 12) | x1); }

int main() {
    printf("\ntimer/t0-trace3\n");
    printf("Timer 0 on dots, one write to MODE a case, then 360 lines read: runs of <resets><stops><resumes> a line, by what the search does for an edge. No assertions.\n\n");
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
    static const uint16_t M[3] = { 0x0101, 0x0103, 0x0105 };
#define ROWS(V, n) write16(T0_MODE, 0); write16(T0_MODE, 0); write16(T0_MODE, 0x0100); for (int m = 0; m < 3; m++) measure<V>(n, M[m], 509);
    ROWS(BOTH, "both") ROWS(DIV, "div") ROWS(STORE, "store") ROWS(NONE, "none") ROWS(MULT, "mult") ROWS(DIVS, "divs") ROWS(BOTH, "both") ROWS(NONE, "none")
    const uint32_t gp08 = ((st0 >> 17) & 3) | (((st0 >> 19) & 1) << 2) | (((st0 >> 20) & 1) << 3) | (((st0 >> 21) & 1) << 4) |
                          (((st0 >> 22) & 1) << 5) | (((st0 >> 16) & 1) << 6) | (((st0 >> 14) & 1) << 7);
    range(0x260, 0xC60);
    write32(GP1, 0x08000000u | gp08);
    write32(GP1, 0x03000000u | ((st0 >> 23) & 1));
    write16(T0_MODE, m0);
    write16(T1_MODE, m1);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ntimer/t0-trace3: Done.\n");
    for (;;) VSync(0);
}
