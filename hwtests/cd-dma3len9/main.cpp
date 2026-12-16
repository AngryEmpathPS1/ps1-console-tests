/*
 * cdrom/cd-dma3len9 - the first DMA3 after a sector load by how long after the load it starts, at CD_DELAY 00020943h (2026-12-16, the CD
 * session; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3len8 (SCPH-7001 x3): the first DMA3 out of a freshly loaded sector, its code warm, reads +6.6 over v0.377.475 and a later
 * one +1.0 - but a cold first one -3.0, and a fixed start delay on every first transfer (experiments/cd7/mk_cdfirst.js) lost the
 * discriminator 40 / 62 over four phases. The cold row's CHCR store comes much later after the load (a cache flush, cold fetches). Does the
 * first transfer's extra cost fade with the time since the load (the decoder still busy with the sector), or depend on something else?
 *
 * WHAT IT DOES. CD_DELAY set to 00020943h once (COM_DELAY as found), then per round and wait W (0, 64, 256, 1024, 4096, 16384 cycles of a
 * timed spin on Timer 2) and length L (16, 32): a sector loaded (Setloc, ReadN, INT1, Want Data, Pause, INT2), the row's code run once with
 * no transfer, the wait, then the row (len2's instrument: Timer 2, CHCR 11000000h, 4 nops, Timer 2 = a, the Busy poll, Timer 2 = p), then the
 * row again at once (a later transfer, the base). 3 rounds. Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console
 * rule 1); CD_DELAY restored before the end.
 *
 * READ IT LIKE THIS. "W<wait> L<L>: <a>/<p> <a2>/<p2> ..." per round - the first transfer's a / p then the later one's (cycles from before
 * the CHCR store; a to the timer read 4 nops after it, p to Busy seen clear; Timer 2, sysclock). No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3len9 --disc --ntsc --frames=20000 --quiet=3000` (or `node tools/hwrunner.js cd-dma3len9 --emu --disc`).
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

extern "C" void l8_flush(void);
__asm__(".set push\n.set noreorder\n.global l8_flush\nl8_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache

#define T2 ((volatile uint16_t *)0x1F801120u)
#define MADR3 ((volatile uint32_t *)0x1F8010B0u)
#define BCR3 ((volatile uint32_t *)0x1F8010B4u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
#define CD_DELAY 0x1F801018u
static uint32_t buf[128];
struct Row { uint16_t a, p; uint8_t ok; };

/* len2's row, its code aligned; ch 0 runs it with no transfer. */
static void __attribute__((noinline, aligned(64))) one(uint32_t ch, uint32_t len, Row &r) {
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF;
    *MADR3 = m; *BCR3 = len;
    const uint16_t s = *T2;
    *CHCR3 = ch;
    __asm__ volatile(".set noreorder\nnop\nnop\nnop\nnop\n.set reorder" : : : "memory");
    const uint16_t e = *T2;
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    const uint16_t f = *T2;
    if (n >= 100000) *CHCR3 = 0;   /* still busy at the bound: stop it */
    r.a = (uint16_t)(e - s); r.p = (uint16_t)(f - s); r.ok = n < 100000 ? 1 : 2;
}

#define NW 6
#define NL 2
#define NR 3
static const uint16_t WW[NW] = { 0, 64, 256, 1024, 4096, 16384 };
static const uint8_t LL[NL] = { 16, 32 };
static Row rows[2][NW][NL][NR];

static void __attribute__((noinline, aligned(64))) spin(uint32_t w) {
    if (!w) return;
    const uint16_t t0 = *T2;
    for (uint32_t n = 0; (uint16_t)(*T2 - t0) < w && n < 100000; n++) {}
}

int main() {
    printf("\ncdrom/cd-dma3len9\n");
    printf("The first DMA3 after a sector load by the wait before it (0-16384 cycles), then a later one, at 00020943h, L 16 and 32.\n");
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
    const uint32_t d0 = read32(CD_DELAY);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x BIOS_DELAY %08x DPCR %08x\n", i3, i2, sm, (unsigned)d0,
           (unsigned)read32(0x1F801020), (unsigned)read32(0x1F801010), (unsigned)read32(0x1F8010F0));
    write32(CD_DELAY, 0x00020943u);
    uint32_t lba = 300, fails = 0; Row sc;
    for (int r = 0; r < NR; r++)
        for (int j = 0; j < NW * NL; j++) {
            const int k = (j + 5 * r) % (NW * NL), w = k / NL, l = k % NL;
            const uint32_t f = load(lba++);
            if (f) { fails++; printf("load %u failed at step %u\n", (unsigned)(lba - 1), (unsigned)f); if (fails > 4) goto out; continue; }
            one(0, LL[l], sc);
            spin(WW[w]);
            one(0x11000000u, LL[l], rows[0][w][l][r]);
            one(0x11000000u, LL[l], rows[1][w][l][r]);
        }
out:
    write32(CD_DELAY, d0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int w = 0; w < NW; w++)
        for (int l = 0; l < NL; l++) {
            printf("W%u L%u:", (unsigned)WW[w], (unsigned)LL[l]);
            for (int r = 0; r < NR; r++)
                for (int x = 0; x < 2; x++) {
                    const Row &o = rows[x][w][l][r];
                    if (o.ok == 0) printf(" -"); else if (o.ok == 2) printf(" STUCK"); else printf(" %u/%u", (unsigned)o.a, (unsigned)o.p);
                }
            printf("\n");
        }
    printf("\nDone.\n");
    for (;;) {}
}
