/*
 * cdrom/cd-dma3grid3 - round 3 of cd-dma3grid: mtc2 and swc2 beside an unchopped DMA3, run from the warmed cache and uncached (2026-12-18,
 * spu-fuzz; the owner is AngryEmpath).
 *
 * WHY. cd-dma3grid / grid2 on the SCPH-7001 x3: beside an unchopped DMA3 loads wait the whole transfer, a store in the first slot (RAM)
 * or two (GP0) does not, and a GTE command (NCT) before a CD status read changes nothing. The CD session's r4 ladders (7001, next
 * feec0a1822) show two shapes those grids lack: 900015-302 - cd.dma3, gte.mtc2, cd.stat (lbu 1F801800h): the console's read does not
 * wait (+16 against the core's +1,301) and the wait lands at the next CHCR poll; 900016-302 - cd.dma3 then gte.swc2: the COLD console
 * waits (+420), the core does not (+1). The fuzz host runs each case cold (uncached fetches) before warm. So: mtc2, swc2, and every row
 * again through its KSEG1 alias (each instruction fetched over the bus).
 *
 * WHAT IT DOES. cd-dma3grid's rows (unchopped CHCR 11000000h, BCR 20h): MADR, BCR stored, Timer 2 read, CHCR stored, N nops, ONE probe P,
 * Timer 2 read; CHCR polled until Busy clears (bounded), the time read again. Cached: each row run once with CHCR 0 first (its code into
 * the cache), then called at its KSEG0 address. Uncached: called at its KSEG1 alias.
 *   P: T none, C CD status (lbu 1F801800h), G GP0 NOP store (sw 1F801810h), M mtc2 then the CD status read, S swc2 to uncached RAM
 *   N 0..8.
 * COP2 on (SR bit 30), interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "<cached|uncached> P<p>: N0 .. N8" each t/end - cycles from before the CHCR store to after the second timer read, and
 * to Busy seen clear. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3grid3 --disc --ntsc --settle=600 --frames=12000 --quiet=6000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;
static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t v) { idx(0); *CD2 = v; }
static uint8_t bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { uint16_t t = readTimer(2); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint8_t waitInt(uint32_t limit) {
    const uint32_t t0 = now();
    for (;;) {
        uint8_t f = irqFlag();
        if (f == 1 || f == 4) f = irqFlag();
        if (f) return f;
        if (now() - t0 > limit) return 0;
    }
}
static uint8_t cmd(uint8_t c, const uint8_t *p, int np, uint32_t limit = 3386880) {
    idx(0); for (int i = 0; i < np; i++) param(p[i]);
    idx(0); *CD1 = c;
    const uint8_t f = waitInt(limit);
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    return f;
}
static uint32_t load(uint32_t lba) {
    const uint32_t a = lba + 150; const uint8_t loc[3] = { bcd(a / 4500), bcd((a / 75) % 60), bcd(a % 75) };
    if (cmd(0x02, loc, 3) != 3) return 1;
    if (cmd(0x06, 0, 0) != 3) return 2;
    if (waitInt(135476000u) != 1) return 3;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0); *CD3 = 0x00; *CD3 = 0x80;
    if (cmd(0x09, 0, 0) != 3) return 4;
    if (waitInt(67738000u) != 2) return 5;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0);
    return (*CD0 & 0x40) ? 0 : 6;
}

static uint32_t buf[64];
static volatile uint32_t ramword;
struct Row { uint16_t t, end; };
#define T2 0x1F801120u

#define DEFROW(P, PRB) template <int N> static void __attribute__((noinline, aligned(16))) row##P(uint32_t ch, uint32_t ad, Row *r) { \
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF; \
    write32(0x1F8010B0, dst); write32(0x1F8010B4, 0x20); \
    uint32_t s, e; \
    __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n move $t9, %3\n lhu %0, 0x1120($t8)\n sw %2, 0x10B8($t8)\n" \
                     ".rept %4\n nop\n.endr\n" PRB " lhu %1, 0x1120($t8)\n nop\n .set reorder\n" \
                     : "=&r"(s), "=&r"(e) : "r"(ch), "r"(ad), "i"(N) : "t1", "t8", "t9", "memory"); \
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { } \
    const uint16_t f = *(volatile uint16_t *)T2; \
    r->t = (uint16_t)(e - s); r->end = (uint16_t)(f - s); }
DEFROW(T, "")
DEFROW(C, "lbu $t1, 0x1800($t8)\n")
DEFROW(G, "sw $zero, 0x1810($t8)\n")
DEFROW(M, "mtc2 $t8, $0\n lbu $t1, 0x1800($t8)\n")
DEFROW(S, "swc2 $0, 0($t9)\n")
typedef void (*RowFn)(uint32_t, uint32_t, Row *);
#define NROW(P) { row##P<0>, row##P<1>, row##P<2>, row##P<3>, row##P<4>, row##P<5>, row##P<6>, row##P<7>, row##P<8> }
static const RowFn FN[5][9] = { NROW(T), NROW(C), NROW(G), NROW(M), NROW(S) };
static const char PN[5] = { 'T', 'C', 'G', 'M', 'S' };
static Row rows[2][5][9];
static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}
static uint32_t getSR() { uint32_t v; __asm__ volatile("mfc0 %0, $12" : "=r"(v)); return v; }
static void setSR(uint32_t v) { __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(v)); }

int main() {
    printf("\ncdrom/cd-dma3grid3\n");
    printf("A 32-word unchopped DMA3 out of the CD FIFO; N nops after its CHCR store, ONE probe (mtc2 / swc2 among them), cached and uncached.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    setSR(getSR() | 0x40000000u);
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x DPCR %08x SR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F8010F0), getSR());
    const uint32_t ram = ((uint32_t)&ramword & 0x1FFFFFFF) | 0xA0000000u;
    Row scratch;
    for (int u = 0; u < 2; u++)
        for (int p = 0; p < 5; p++)
            for (int n = 0; n < 9; n++) {
                if (!need()) goto out;
                RowFn f = FN[p][n];
                if (u) f = (RowFn)(((uint32_t)f & 0x1FFFFFFFu) | 0xA0000000u);   /* its KSEG1 alias: every fetch over the bus */
                else f(0, ram, &scratch);   /* no transfer: the row's code into the cache */
                f(0x11000000u, ram, &rows[u][p][n]);
            }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int u = 0; u < 2; u++)
        for (int p = 0; p < 5; p++) {
            printf("%s P%c:", u ? "uncached" : "cached", PN[p]);
            for (int n = 0; n < 9; n++) { const Row &r = rows[u][p][n]; printf(" N%u:%u/%u", n, r.t, r.end); }
            printf("\n");
        }
    printf("\nDone.\n");
    for (;;) {}
}
