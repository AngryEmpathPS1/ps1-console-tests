/*
 * cdrom/cd-dma3dpcr4 - what holds a DMA3 back long enough for a DPCR store turning channel 3 off to stop it: r3's frozen cases rebuilt word for
 * word, one piece changed a row (2026-12-08, the CD session, for main's SCPH-7001 scoreboard work; the owner is AngryEmpath).
 *
 * WHY. Three r3 cases (~14,500 of r3's ~18,100 cycles of CD error left) are a fuzz dpcr op right behind a dma3 op, and the SCPH-7001 never
 * runs that transfer. `modelscore try` variants on the 7001 (experiments/cd7/cd-dma3frz.tar.gz, STATUS "r3's three DPCR freezes") found
 * three different conditions. 900014-304 (CHCR store at P0) freezes cold with nothing else. 900011-300 (P1) freezes warm only after a DMA6
 * OTC of 8 or 64 words started just before it (not 1 word, not unstarted). 900013-309 (P3) freezes cold only with a CD_DELAY load / store /
 * restore right AFTER the dpcr op (the load alone does not).
 * hwtests/cd-dma3dpcr3's rule (P3 always, P0 cold, P1 / P2 never) fits only the first. This test asks each condition apart.
 *
 * WHAT IT DOES. cd-dma3dpcr's load (a sector waits in the FIFO, the drive paused). rows.s:
 *   O rows (ro_start, ro_nostart): 900011-300 ops 0-3 at their own words - a DMA6 OTC of N words (1, 2, 4, 8, 16, 64; or MADR / BCR stored
 *     but not started), an ALU word, the dma3 op (CHCR store word 25: P1), the dpcr op - then nops and Timer 2.
 *   D rows (dPfK, dPnK): the dma3 op with its CHCR store at P (3, 0, 1), the dpcr op (n: three nops instead), then 35 words that are nops
 *     (f0), a CD_DELAY load only (f1), the load and the same value stored at word 5 and again at word 34 (f2, r3 round 2's 'cdd'), the same on
 *     COM_DELAY (f3) or SPU_DELAY (f4), the store at word 5 only (f5), or the two stores with no load there (f6: the value loaded earlier).
 *   Each row C after BIOS FlushCache (every line cold) and W at once again (warm). Two passes, the second printed. Then as cd-dma3dpcr3:
 *   Busy polled 300 times, the words moved, BCR / MADR / CHCR, DPCR on again, Busy's end. Interrupts off, the CD's flags polled, every wait
 *   bounded (CLAUDE.md console rule 1). Only the drive's normal commands.
 *
 * READ IT LIKE THIS. "d3f2 C: e .. f ../<polls> moved <w> ...": polls 300 and moved 0 = the transfer never started (the DPCR store landed
 * first); a small poll count = it ran. The n rows (no dpcr op) say how long the transfer and the stores after it take. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3dpcr4 --disc --ntsc --frames=6000 --quiet=3000`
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
    if (cmd(0x02, loc, 3, 33868800u) != 3) return 1;   /* bounded at 1 s: the drive program may still be spinning up (cd-dma3fill) */
    if (cmd(0x06, 0, 0, 33868800u) != 3) return 2;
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
static uint32_t otc[64];
#define T2 ((volatile uint16_t *)0x1F801120u)
#define MADR3 ((volatile uint32_t *)0x1F8010B0u)
#define BCR3 ((volatile uint32_t *)0x1F8010B4u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
#define CHCR6 ((volatile uint32_t *)0x1F8010E8u)
#define DPCRR ((volatile uint32_t *)0x1F8010F0u)
struct Row { uint16_t e, f, polls, h; uint8_t moved1, moved2; uint32_t bcr1, madr1, chcr1, bcr2, madr2; };
static uint32_t dOn, dOff;

static uint8_t moved() { uint8_t n = 0; for (int i = 0; i < 32; i++) if (((volatile uint32_t *)buf)[i] != 0x5A5A5A5Au) n++; return n; }
static void __attribute__((noinline)) after(Row &r, uint16_t s) {
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 300) n++;
    r.f = (uint16_t)(*T2 - s); r.polls = (uint16_t)n;
    r.bcr1 = *BCR3; r.madr1 = *MADR3; r.chcr1 = *CHCR3; r.moved1 = moved();
    *DPCRR = dOn;
    for (uint32_t k = 0; (*CHCR3 & 0x01000000) && k < 100000; k++) { }
    for (uint32_t k = 0; (*CHCR6 & 0x01000000) && k < 100000; k++) { }
    r.h = (uint16_t)(*T2 - s);
    r.bcr2 = *BCR3; r.madr2 = *MADR3; r.moved2 = moved();
}
typedef uint32_t (*Fn)(uint32_t, uint32_t, uint32_t, uint32_t);
extern "C" {
    uint32_t ro_start(uint32_t, uint32_t, uint32_t, uint32_t); uint32_t ro_nostart(uint32_t, uint32_t, uint32_t, uint32_t);
#define D(n) uint32_t n(uint32_t, uint32_t, uint32_t, uint32_t);
    D(d3f0) D(d3f1) D(d3f2) D(d3f3) D(d3f4) D(d3f5) D(d3f6) D(d3n0) D(d3n2)
    D(d0f0) D(d0f1) D(d0f2) D(d0f3) D(d0f4) D(d0f5) D(d0f6) D(d0n0) D(d0n2)
    D(d1f0) D(d1f1) D(d1f2) D(d1f3) D(d1f4) D(d1f5) D(d1f6) D(d1n0) D(d1n2)
#undef D
    void am_flush();
}
__asm__(".set push\n.set noreorder\n.global am_flush\nam_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache (as at-memctrl4)
struct Ent { Fn fn; const char *name; uint32_t otcN; };
#define E(n) { n, #n, 0 },
static const Ent ENTS[] = {
    { ro_start, "o1", 1 }, { ro_start, "o2", 2 }, { ro_start, "o4", 4 }, { ro_start, "o8", 8 }, { ro_start, "o16", 16 }, { ro_start, "o64", 64 },
    { ro_nostart, "o8ns", 8 },
    E(d3f0) E(d3f1) E(d3f2) E(d3f3) E(d3f4) E(d3f5) E(d3f6) E(d3n0) E(d3n2)
    E(d0f0) E(d0f1) E(d0f2) E(d0f3) E(d0f4) E(d0f5) E(d0f6) E(d0n0) E(d0n2)
    E(d1f0) E(d1f1) E(d1f2) E(d1f3) E(d1f4) E(d1f5) E(d1f6) E(d1n0) E(d1n2)
};
#undef E
#define NE (sizeof ENTS / sizeof ENTS[0])
static Row rows[NE][2];

static void __attribute__((noinline)) row(const Ent &en, int how, Row &r) {
    for (int i = 0; i < 64; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF, om = ((uint32_t)&otc[63]) & 0x1FFFFFFF, n = en.otcN ? en.otcN : 1;
    if (how == 0) am_flush();
    const uint16_t s = *T2;
    const uint16_t e = (uint16_t)en.fn(m, dOff, om, n);
    r.e = (uint16_t)(e - s);
    after(r, s);
}

int main() {
    printf("\ncdrom/cd-dma3dpcr4\n");
    printf("r3's frozen DMA3 cases rebuilt word for word: DPCR's channel 3 off right after the CHCR store, one piece changed a row; C cold, W warm.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    const uint32_t dpcr0 = read32(0x1F8010F0);
    dOn = dpcr0 | 0x08008000u; dOff = dOn & ~0x00008000u;   /* channels 3 and 6 on (the OTC rows); off: channel 3 only */
    write32(0x1F8010F0, dOn);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x SPU_DELAY %08x, DPCR %08x\n", i3, i2, sm, read32(0x1F801018),
           read32(0x1F801020), read32(0x1F801014), dpcr0);
    uint32_t lba = 700, used = 16, fails = 0;
    for (int rep = 0; rep < 2; rep++)
        for (uint32_t k = 0; k < NE; k++)
            for (int how = 0; how < 2; how++) {
                if (used == 16) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                Row t; row(ENTS[k], how, t); used++;
                if (rep) rows[k][how] = t;   /* the first pass warms the host's own code; the second is printed */
            }
out:
    write32(0x1F8010F0, dpcr0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (uint32_t k = 0; k < NE; k++)
        for (int how = 0; how < 2; how++) {
            const Row &r = rows[k][how];
            printf("%s %c: e %u f %u/%u moved %u bcr %08x madr %06x chcr %08x | on: h %u moved %u bcr %08x madr %06x\n", ENTS[k].name, "CW"[how],
                   r.e, r.f, r.polls, r.moved1, r.bcr1, r.madr1 & 0xFFFFFF, r.chcr1, r.h, r.moved2, r.bcr2, r.madr2 & 0xFFFFFF);
        }
    printf("\nDone.\n");
    for (;;) {}
}
