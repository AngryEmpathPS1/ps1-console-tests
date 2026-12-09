/*
 * cdrom/cd-dma3fill - does the I-cache line fill the CPU runs into right behind a DMA3 CHCR store go before the transfer, or wait for it?
 * (2026-12-08, the CD session, for main's SCPH-7001 scoreboard work; the owner is AngryEmpath).
 *
 * WHY. On the SCPH-7001, r3's 900012-304 (a chopped DMA3, CHCR 11240100h; the store at word 2 of its line, the next line cold) takes 966
 * cycles cold where the emulator, which holds that fill until the transfer's first 16-word piece ends, takes 1,350. Letting such a fill go
 * first (experiments/land_fillfirst.js) gives 965 - but moves two other r3 cases one poll away from the console (900010-309: the store at
 * word 3, 1-word pieces; 900010-308: word 0, not chopped, the fill four words on), and hwtests/cd-dma3chop's cold row (a CALL after the
 * store) holds its fill. So what decides it: the store's word in its line, the distance to the fill, chopping, the cache state?
 *
 * WHAT IT DOES. cd-dma3dpcr's load (Setloc / ReadN / INT1 / Want Data / Pause / INT2: a sector waits in the data FIFO, the drive paused).
 * rows.s: flP stores MADR / BCR / CHCR in the fuzz op's spacing, the CHCR store at word P of its line, then 3-P nops, and the NEXT line
 * holds a register loop of 150 turns, then a Timer 2 read: a = Timer 2 from before the call to after the loop. flJ: the store at word 1, then
 * a jump (j + delay slot, the same distance as P1) to a line of its own holding the same loop. Then Busy polled (bounded): f = its end.
 * Each row three ways: C after BIOS FlushCache (every line cold), W at once again (warm), E with only the loop's line evicted (feP, a stub
 * 4,096 bytes on). CHCR 11000000h (32 words, not chopped), 11240100h (16-word pieces, 4-cycle CPU windows), 11300100h (1-word, 8-cycle).
 * Two passes, the second printed. Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1). Only the drive's
 * normal commands.
 *
 * READ IT LIKE THIS. "P2 E 11240100: a .. f ..". The loop is ~300 cycles from the cache. Not chopped: a fill that WAITS puts the loop after
 * the transfer (a ~ f + 300); one that GOES FIRST runs it beside the transfer (a ~ f). Chopped 16 / 4: a fill that waits starts the loop
 * after the first piece (~390 later). 1 / 8: ~25 later. W rows fill nothing: the reference. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3fill --disc --ntsc --frames=6000 --quiet=3000`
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
    if (cmd(0x02, loc, 3, 33868800u) != 3) return 1;   /* bounded at 1 s: the drive program may still be spinning up */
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
#define T2 ((volatile uint16_t *)0x1F801120u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
struct Row { uint16_t a, f, polls; uint8_t moved; };
static Row rows[5][3][3];   /* [P 0-3, J][cold, warm, loop line evicted][CHCR] */
static const uint32_t CHCRS[3] = { 0x11000000u, 0x11240100u, 0x11300100u };

static uint8_t moved() { uint8_t n = 0; for (int i = 0; i < 32; i++) if (((volatile uint32_t *)buf)[i] != 0x5A5A5A5Au) n++; return n; }
extern "C" { uint32_t fl0(uint32_t, uint32_t); uint32_t fl1(uint32_t, uint32_t); uint32_t fl2(uint32_t, uint32_t); uint32_t fl3(uint32_t, uint32_t);
             uint32_t flJ(uint32_t, uint32_t); void fe0(); void fe1(); void fe2(); void fe3(); void feJ(); void am_flush(); }
__asm__(".set push\n.set noreorder\n.global am_flush\nam_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache (as at-memctrl4)
typedef uint32_t (*FlFn)(uint32_t, uint32_t);
typedef void (*EvFn)();
static const FlFn FL[5] = { fl0, fl1, fl2, fl3, flJ };
static const EvFn EV[5] = { fe0, fe1, fe2, fe3, feJ };
static void __attribute__((noinline)) row(int P, int how, int c, Row &r) {
    for (int i = 0; i < 64; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF, ch = CHCRS[c];
    if (how == 0) am_flush(); else if (how == 2) EV[P]();
    const uint16_t s = *T2;
    const uint16_t e = (uint16_t)FL[P](m, ch);
    r.a = (uint16_t)(e - s);
    uint32_t n = 0;
    while ((*CHCR3 & 0x01000000) && n < 100000) n++;
    r.f = (uint16_t)(*T2 - s); r.polls = (uint16_t)n; r.moved = moved();
}

int main() {
    printf("\ncdrom/cd-dma3fill\n");
    printf("A 32-word DMA3 out of the CD FIFO; the CPU runs into the next cache line (P: the CHCR store's word; J: jumps there) and a 150-turn loop; C cold, W warm, E loop line evicted.\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    const uint32_t dpcr0 = read32(0x1F8010F0);
    write32(0x1F8010F0, dpcr0 | 0x00008000u);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x, DPCR %08x\n", i3, i2, sm, read32(0x1F801018), read32(0x1F801020), dpcr0);
    uint32_t lba = 700, used = 16, fails = 0;
    for (int rep = 0; rep < 2; rep++)
        for (int P = 0; P < 5; P++)
            for (int c = 0; c < 3; c++)
                for (int how = 0; how < 3; how++) {
                    if (used == 16) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                    Row t; row(P, how, c, t); used++;
                    if (rep) rows[P][how][c] = t;   /* the first pass warms the host's own code; the second is printed */
                }
out:
    write32(0x1F8010F0, dpcr0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int P = 0; P < 5; P++)
        for (int c = 0; c < 3; c++)
            for (int how = 0; how < 3; how++) {
                const Row &r = rows[P][how][c];
                printf("%c%c %c %08x: a %u f %u/%u moved %u\n", P < 4 ? 'P' : 'J', P < 4 ? '0' + P : '1', "CWE"[how], CHCRS[c], r.a, r.f, r.polls, r.moved);
            }
    printf("\nDone.\n");
    for (;;) {}
}
