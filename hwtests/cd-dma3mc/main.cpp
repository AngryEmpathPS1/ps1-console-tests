/*
 * cdrom/cd-dma3mc - a memory-control register access in a DMA3's first pieces, placed by nops after the CHCR store (2026-12-14, the CD
 * session; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3free on the SCPH-7001 x3: a SPU_DELAY (1F801014h) read 8 nops after the CHCR store of a DMA3 in 1-word pieces with
 * 1-cycle windows costs the console 208 cycles (4 nops: 67, as every other region) and its transfer ends ~130 later than its other rows -
 * as if the access held the bus from the CPU and the DMA both; an emulator that pays it one piece reads 65. r3 900014-308's op 20 is a
 * SPU_DELAY store and CD reads beside such a DMA3. This test places the access finely and asks whether a read, a store or another
 * memory-control register does it.
 *
 * WHAT IT DOES. The fuzz host's load (hwtests/fuzz-all main.cpp cdLoad), so a sector waits in the data FIFO, the drive paused. Then rows,
 * each run once with CHCR 0 first (its code into the cache): MADR, BCR 32 stored, Timer 2 read, CHCR stored, N nops, ONE access P, Timer 2
 * read; CHCR polled until Busy clears (bounded), the time read again.
 *   CHCR 11000000h (unchopped), 11000100h (1-word pieces / 1-cycle windows), 11430100h (8 / 16); N 4, 6, 8, 10, 12, 16, 24
 *   P: T Timer 2 (the second read itself), L SPU_DELAY read (lw 1F801014h), S SPU_DELAY stored back (sw, the value read before the row),
 *      C CD_DELAY read (lw 1F801018h), O COM_DELAY read (lw 1F801020h)
 * Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "<chcr> P<p>: N4 N6 ... N24" each t/end - cycles from before the CHCR store to after the second timer read, to Busy
 * seen clear. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3mc --disc --ntsc --settle=600 --frames=9000 --quiet=6000`.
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
    write32(0x1F8010B0, dst); write32(0x1F8010B4, 32); \
    uint32_t s, e; \
    __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n move $t9, %3\n lhu %0, 0x1120($t8)\n sw %2, 0x10B8($t8)\n" \
                     ".rept %4\n nop\n.endr\n" PRB " lhu %1, 0x1120($t8)\n nop\n .set reorder\n" \
                     : "=&r"(s), "=&r"(e) : "r"(ch), "r"(ad), "i"(N) : "t1", "t8", "t9", "memory"); \
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { } \
    const uint16_t f = *(volatile uint16_t *)T2; \
    r->t = (uint16_t)(e - s); r->end = (uint16_t)(f - s); }
DEFROW(T, "")
DEFROW(L, "lw $t1, 0x1014($t8)\n")
DEFROW(S, "sw $t9, 0x1014($t8)\n")
DEFROW(C, "lw $t1, 0x1018($t8)\n")
DEFROW(O, "lw $t1, 0x1020($t8)\n")
typedef void (*RowFn)(uint32_t, uint32_t, Row *);
#define SEVEN(P) { row##P<4>, row##P<6>, row##P<8>, row##P<10>, row##P<12>, row##P<16>, row##P<24> }
static const RowFn FN[5][7] = { SEVEN(T), SEVEN(L), SEVEN(S), SEVEN(C), SEVEN(O) };
static const char PN[5] = { 'T', 'L', 'S', 'C', 'O' };
static const uint32_t CHCRS[3] = { 0x11000000u, 0x11000100u, 0x11430100u };
static const uint32_t NS[7] = { 4, 6, 8, 10, 12, 16, 24 };
static Row rows[3][5][7];
static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}

int main() {
    printf("\ncdrom/cd-dma3mc\n");
    printf("A 32-word DMA3 out of the CD FIFO; N nops after its CHCR store, ONE memory-control access, then Timer 2.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x SPU_DELAY %08x DPCR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801014), read32(0x1F8010F0));
    const uint32_t spud = read32(0x1F801014);
    Row scratch;
    for (int c = 0; c < 3; c++)
        for (int p = 0; p < 5; p++)
            for (int n = 0; n < 7; n++) {
                if (!need()) goto out;
                const uint32_t ad = spud;   /* S stores it back: the same value */
                FN[p][n](0, ad, &scratch);   /* no transfer: the row's code into the cache */
                FN[p][n](CHCRS[c], ad, &rows[c][p][n]);
            }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int c = 0; c < 3; c++)
        for (int p = 0; p < 5; p++) {
            printf("%08x P%c:", CHCRS[c], PN[p]);
            for (int n = 0; n < 7; n++) { const Row &r = rows[c][p][n]; printf(" N%u:%u/%u", NS[n], r.t, r.end); }
            printf("\n");
        }
    printf("\nDone.\n");
    for (;;) {}
}
