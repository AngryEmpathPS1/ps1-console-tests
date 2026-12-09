/*
 * cdrom/cd-dma3dpcr3 - a DPCR store turning DMA3 off, its words on the cache line after the CHCR store's (2026-12-07, the CD session, for
 * main's SCPH-7001 scoreboard work; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3dpcr and cd-dma3dpcr2 (five consoles alike): a DPCR store that turns channel 3 off stops a DMA3 only when it lands before
 * the transfer takes the bus, and in the fuzz dma3 op's own layout (lui / ori / sw DPCR right after the CHCR store) it never did there. Yet on
 * the SCPH-7001 the r3 cases 900011-300 (warm) and 900013-309 (cold) froze: a verbose run (modelscore verbose, round cdG) reads the next dma3
 * op's poll counter 0 (Busy through its 400 polls) where the core reads 399. Both put the DPCR words on the NEXT cache line - 300 its CHCR
 * store at word 1, 309 at word 3 - and each froze in the run where, it seems, the CHCR store's line was cached and the next was not. So: does
 * an I-cache line fill right behind the CHCR store hold the bus long enough for the DPCR store to land first?
 *
 * WHAT IT DOES. cd-dma3dpcr's load. rows.s: dpP stores MADR / BCR / CHCR as the fuzz op does (sw; lui; ori; sw; lui; sw CHCR at word P of
 * its line), then or; nop; sw DPCR (bit 15 clear) and reads Timer 2; P 0 keeps the DPCR words in the CHCR store's line, P 1-3 put some or
 * all of them on the next. Each P three times: C after BIOS FlushCache (every line cold), W at once again (warm), E with only the next line
 * evicted (evP, a stub 4,096 bytes on). Two passes, the second printed. Then as cd-dma3dpcr: Busy polled 300 times, the words moved, DPCR on
 * again, Busy's end. Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1). Only the drive's normal commands.
 *
 * READ IT LIKE THIS. "P1 E: e .. f ../<polls> moved <w> ...": polls 300 and moved 0 = the DPCR store landed before the take. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3dpcr3 --disc --ntsc --frames=6000 --quiet=3000`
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
#define T2 ((volatile uint16_t *)0x1F801120u)
#define MADR3 ((volatile uint32_t *)0x1F8010B0u)
#define BCR3 ((volatile uint32_t *)0x1F8010B4u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
#define DPCRR ((volatile uint32_t *)0x1F8010F0u)
struct Row { uint16_t e, f, polls, h; uint8_t moved1, moved2; uint32_t bcr1, madr1, chcr1, bcr2, madr2; };
static Row rows[4][3];   /* [P][cold, warm, next line evicted] */
static uint32_t dOn, dOff;

static uint8_t moved() { uint8_t n = 0; for (int i = 0; i < 32; i++) if (((volatile uint32_t *)buf)[i] != 0x5A5A5A5Au) n++; return n; }
static void __attribute__((noinline)) after(Row &r, uint16_t s) {
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 300) n++;
    r.f = (uint16_t)(*T2 - s); r.polls = (uint16_t)n;
    r.bcr1 = *BCR3; r.madr1 = *MADR3; r.chcr1 = *CHCR3; r.moved1 = moved();
    *DPCRR = dOn;
    for (uint32_t k = 0; (*CHCR3 & 0x01000000) && k < 100000; k++) { }
    r.h = (uint16_t)(*T2 - s);
    r.bcr2 = *BCR3; r.madr2 = *MADR3; r.moved2 = moved();
}
extern "C" { uint32_t dp0(uint32_t, uint32_t); uint32_t dp1(uint32_t, uint32_t); uint32_t dp2(uint32_t, uint32_t); uint32_t dp3(uint32_t, uint32_t);
             void ev0(); void ev1(); void ev2(); void ev3(); void am_flush(); }
__asm__(".set push\n.set noreorder\n.global am_flush\nam_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache (as at-memctrl4)
typedef uint32_t (*DpFn)(uint32_t, uint32_t);
typedef void (*EvFn)();
static const DpFn DP[4] = { dp0, dp1, dp2, dp3 };
static const EvFn EV[4] = { ev0, ev1, ev2, ev3 };
static void __attribute__((noinline)) row(int P, int how, Row &r) {
    for (int i = 0; i < 64; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF, off = dOff;
    if (how == 0) am_flush(); else if (how == 2) EV[P]();
    const uint16_t s = *T2;
    const uint16_t e = (uint16_t)DP[P](m, off);
    r.e = (uint16_t)(e - s);
    after(r, s);
}

int main() {
    printf("\ncdrom/cd-dma3dpcr3\n");
    printf("A 32-word DMA3 out of the CD FIFO; DPCR's channel 3 off right after the CHCR store at word P of its line; C cold, W warm, E next line evicted.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    const uint32_t dpcr0 = read32(0x1F8010F0);
    dOn = dpcr0 | 0x00008000u; dOff = dOn & ~0x00008000u;
    write32(0x1F8010F0, dOn);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x, DPCR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020), dpcr0);
    uint32_t lba = 700, used = 16, fails = 0;
    for (int rep = 0; rep < 2; rep++)
        for (int P = 0; P < 4; P++)
            for (int how = 0; how < 3; how++) {
                if (used == 16) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                Row t; row(P, how, t); used++;
                if (rep) rows[P][how] = t;   /* the first pass warms the host's own code; the second is printed */
            }
out:
    write32(0x1F8010F0, dpcr0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int P = 0; P < 4; P++)
        for (int how = 0; how < 3; how++) {
            const Row &r = rows[P][how];
            printf("P%u %c: e %u f %u/%u moved %u bcr %08x madr %06x chcr %08x | on: h %u moved %u bcr %08x madr %06x\n", P, "CWE"[how],
                   r.e, r.f, r.polls, r.moved1, r.bcr1, r.madr1 & 0xFFFFFF, r.chcr1, r.h, r.moved2, r.bcr2, r.madr2 & 0xFFFFFF);
        }
    printf("\nDone.\n");
    for (;;) {}
}
