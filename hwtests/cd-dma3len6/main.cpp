/*
 * cdrom/cd-dma3len6 - cd-dma3len5 with an instrument that cannot run ahead of the DMA, plus the DMA3's bus-grab latency
 * (2026-12-11, the CD session; the owner is AngryEmpath).
 *
 * WHY. cd-dma3len5 on the 7001 x2 and 9001: most rows read a = 13 - the 4 nops and the Timer 2 read after the CHCR store ran from
 * the I-cache (its DMAs come back to back, so the code stays warm) and the timer read reached the bus BEFORE the DMA took it; only
 * rows whose code was cold (the first DMA after a sector load, the long rows) waited. cd-dma3len - len4 timed each DMA after a load
 * or a polling loop. So a DMA3 holds the CPU off only from some cycles after the CHCR store: a start-latency measurement in itself.
 *
 * WHAT IT DOES. cd-dma3len5's items, each DMA timed twice: a = Timer 2 after 4 nops (len - len4's instrument), p = Timer 2 after
 * the Busy poll ends (cannot run ahead: a poll that reaches the bus before the DMA reads Busy set and polls again).
 *  A - the dense staircase: L 1-40, 60-68, 124-132, 252-260, 504-512, at the BIOS's CD_DELAY (24 a word) and at 00020943h (40).
 *  S - 32 words split a + b, a 1-15, the second DMA started as soon as the first's Busy clears.
 *  O - L 9, 17, 33 at destination byte offsets 0, 4 ... 60 into a 4 KB-aligned buffer (moves with the address = RAM side).
 *  X - L 17 starting k words (1-16) below the buffer's 1 KB mark.
 *  N - a 32-word DMA with N nops (0-32) before the timer read, twice in a row (the second with its code warm): a jumps from
 *      ~N + 9 to the whole DMA once N passes the cycle the DMA takes the bus.
 * A sector loaded (512 words, mode 80h), then as many items as fit (len3 / len4: neither the sector position nor a DMA just before
 * moves the cost), 4 rounds, the order rotated. Interrupts off, every wait bounded (console rule 1), CD_DELAY restored; the
 * ordinary command set only.
 *
 * READ IT LIKE THIS. A / O / X rows `a/p` per round; S rows `a1/p1/a2/p2/t` (t = first store to the second's poll end); N rows
 * `a1/p1/a2/p2` (1 = first, 2 = warm). No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3len6 --disc --ntsc --frames=20000 --quiet=3000`.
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

static uint32_t buf[1024] __attribute__((aligned(4096)));
#define T2 ((volatile uint16_t *)0x1F801120u)
#define MADR3 ((volatile uint32_t *)0x1F8010B0u)
#define BCR3 ((volatile uint32_t *)0x1F8010B4u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
#define CD_DELAY 0x1F801018u
#define NROUND 4
#define MAXI 260

enum { KA = 0, KS, KO, KX, KN };
struct Item { uint8_t kind, w40; uint16_t len, off, len2; };
struct Res { uint16_t a, p, b, q, t; uint8_t ok; };
static Item items[MAXI];
static Res res[MAXI][NROUND];
static int ni;

static void add(uint8_t kind, uint8_t w40, uint16_t len, uint16_t off, uint16_t len2) {
    if (ni < MAXI) { items[ni].kind = kind; items[ni].w40 = w40; items[ni].len = len; items[ni].off = off; items[ni].len2 = len2; ni++; }
}

// One DMA3 of len words to physical address m. s = Timer 2 before the CHCR store; a = to N nops after it; p = to the Busy poll's
// end. 0 if Busy never clears.
template <int N> static uint8_t __attribute__((noinline)) oneN(uint32_t m, uint32_t len, uint16_t &s, uint16_t &a, uint16_t &p) {
    *MADR3 = m; *BCR3 = len;
    s = *T2;
    *CHCR3 = 0x11000000u;
    __asm__ volatile(".set noreorder\n.rept %0\nnop\n.endr\n.set reorder" : : "i"(N) : "memory");
    const uint16_t e = *T2;
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    if (n >= 100000) { *CHCR3 = 0; return 0; }
    const uint16_t f = *T2;
    a = (uint16_t)(e - s); p = (uint16_t)(f - s);
    return 1;
}
typedef uint8_t (*OneFn)(uint32_t, uint32_t, uint16_t &, uint16_t &, uint16_t &);
static const uint8_t NS[11] = { 0, 2, 4, 6, 8, 10, 12, 16, 20, 24, 32 };
static const OneFn NF[11] = { oneN<0>, oneN<2>, oneN<4>, oneN<6>, oneN<8>, oneN<10>, oneN<12>, oneN<16>, oneN<20>, oneN<24>, oneN<32> };

int main() {
    printf("\ncdrom/cd-dma3len6\n");
    printf("DMA3s out of a loaded sector, each timed by 4 nops (a) and by the Busy poll's end (p): A the staircase (L 1-40, 60-68,\n");
    printf("124-132, 252-260, 504-512 at 24 and 40 a word), S 32 split a+b, O offsets 0-60 bytes, X a 1 KB mark, N 0-32 nops before\n");
    printf("the timer read (twice, the second warm). 4 rounds. Needs a data disc. No assertions.\n\n");
    for (int w = 0; w < 2; w++) {
        for (int l = 1; l <= 40; l++) add(KA, w, l, 0, 0);
        for (int l = 60; l <= 68; l++) add(KA, w, l, 0, 0);
        for (int l = 124; l <= 132; l++) add(KA, w, l, 0, 0);
        for (int l = 252; l <= 260; l++) add(KA, w, l, 0, 0);
        for (int l = 504; l <= 512; l++) add(KA, w, l, 0, 0);
    }
    for (int a = 1; a <= 15; a++) add(KS, 0, a, 0, 32 - a);
    static const uint16_t OL[3] = { 9, 17, 33 };
    for (int k = 0; k < 3; k++) for (int o = 0; o < 64; o += 4) add(KO, 0, OL[k], o, 0);
    for (int k = 1; k <= 16; k++) add(KX, 0, 17, 1024 - 4 * k, 0);
    for (int k = 0; k < 11; k++) add(KN, 0, 32, k, 32);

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
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x, %d items, buffer %08x\n", i3, i2, sm, (unsigned)d0,
           (unsigned)read32(0x1F801020), ni, (unsigned)(uint32_t)buf);
    uint32_t lba = 300, fails = 0, loads = 0;
    const uint32_t base = (uint32_t)buf & 0x1FFFFFFF;
    for (int r = 0; r < NROUND; r++) {
        uint32_t rem = 0;
        for (int j = 0; j < ni; j++) {
            const int q = (j * 13 + 37 * r) % ni;
            const Item &it = items[q];
            Res &o = res[q][r];
            const uint32_t need = it.len + it.len2;
            if (need > rem) {
                write32(CD_DELAY, d0);
                const uint32_t f = load(lba++); loads++;
                if (f) { fails++; printf("load %u failed at step %u\n", (unsigned)(lba - 1), (unsigned)f); o.ok = 0; rem = 0; if (fails > 4) goto out; continue; }
                rem = 512;
            }
            rem -= need;
            write32(CD_DELAY, it.w40 ? 0x00020943u : d0);
            uint16_t s1, s2;
            if (it.kind == KS) {
                if (!oneN<4>(base, it.len, s1, o.a, o.p)) { o.ok = 2; rem = 0; continue; }
                if (!oneN<4>(base + 4 * it.len, it.len2, s2, o.b, o.q)) { o.ok = 2; rem = 0; continue; }
                o.t = (uint16_t)(s2 + o.q - s1);
            } else if (it.kind == KN) {
                if (!NF[it.off](base, 32, s1, o.a, o.p)) { o.ok = 2; rem = 0; continue; }
                if (!NF[it.off](base + 128, 32, s2, o.b, o.q)) { o.ok = 2; rem = 0; continue; }
            } else if (!oneN<4>(base + it.off, it.len, s1, o.a, o.p)) { o.ok = 2; rem = 0; continue; }
            o.ok = 1;
        }
    }
out:
    write32(CD_DELAY, d0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("%u sectors loaded\n", (unsigned)loads);
    for (int i = 0; i < ni; i++) {
        const Item &it = items[i];
        if (it.kind == KA) printf("A%u L%u o0:", it.w40 ? 40u : 24u, (unsigned)it.len);
        else if (it.kind == KO) printf("O L%u o%u:", (unsigned)it.len, (unsigned)it.off);
        else if (it.kind == KX) printf("X L%u k%u:", (unsigned)it.len, (unsigned)((1024 - it.off) / 4));
        else if (it.kind == KN) printf("N%u L32:", (unsigned)NS[it.off]);
        else printf("S %u+%u:", (unsigned)it.len, (unsigned)it.len2);
        for (int r = 0; r < NROUND; r++) {
            const Res &o = res[i][r];
            if (o.ok == 0) printf(" -"); else if (o.ok == 2) printf(" STUCK");
            else if (it.kind == KS) printf(" %u/%u/%u/%u/%u", (unsigned)o.a, (unsigned)o.p, (unsigned)o.b, (unsigned)o.q, (unsigned)o.t);
            else if (it.kind == KN) printf(" %u/%u/%u/%u", (unsigned)o.a, (unsigned)o.p, (unsigned)o.b, (unsigned)o.q);
            else printf(" %u/%u", (unsigned)o.a, (unsigned)o.p);
        }
        printf("\n");
    }
    printf("\ncdrom/cd-dma3len6: Done.\n");
    for (;;) {}
}
