/*
 * cdrom/cd-dma3dpcr5 - does a DPCR store turning channel 3 off stop a DMA3, by what follows it: the instructions between it and the fuzz
 * host's Timer 2 read, the nops between the CHCR store and it, and the CHCR store's word in its line (2026-12-09, the CD session, for main's
 * SCPH-7001 scoreboard work; the owner is AngryEmpath).
 *
 * WHY. fuzz-3's prefix ladder (tools/ladder.js, r3's failing cases cut after op k on the SCPH-7001) found 900011-300's prefix ending at its dpcr
 * op FROZEN cold (tCold 60, the transfer's RAM unwritten) and the prefix one ALU op longer RUN (1,014); this core runs both. A prefix's last
 * op returns (jr ra; nop) straight into the host's cached Timer 2 read (hwtests/fuzz-all/wrap.s fz_timed). hwtests/cd-dma3dpcr4 had the same
 * ops 0-3 followed by 29 nops and never froze cold, and froze P0 rows warm unless a CD_DELAY / SPU_DELAY store came 5 words after (STATUS
 * "r3's three DPCR freezes"; its KNOWN-OPEN names this sweep as what would settle it).
 *
 * WHAT IT DOES. cd-dma3dpcr4's load (a sector waits in the FIFO, the drive paused). Every row is called through rs_host, the host's own call:
 * a burn loop in cached code, then one cache line "lhu Timer 2; jalr body; nop; lhu Timer 2". rows.s (generated, scratch/cd7/mk_dpcr5.js):
 *   oh_mM  900011-300 ops 0-3 word for word (DMA6 OTC of 8 words, an ALU word, the dma3 op with CHCR at word 25 = P1, the dpcr op), then M
 *          ALU words (op 4's srlv / sll / addu), then jr ra: M = 0 is the ladder's frozen prefix, M = 3 its running one
 *   oi_mM  the same with a Timer 2 read inside the body after the M words
 *   oh_nN  N nops between the CHCR store and the dpcr op, M = 0;  ox: no dpcr op (three nops)
 *   dP_mM / dP_nN / dPx  the same without the OTC, the CHCR store at word P (1, 0, 3) of its line
 *   Each row C after BIOS FlushCache (every line cold) and W at once again (warm). Two passes, the second printed. Then as cd-dma3dpcr4:
 *   Busy polled 300 times, the words moved, BCR / MADR / CHCR, DPCR on again, Busy's end. Interrupts off, the CD's flags polled, every wait
 *   bounded (CLAUDE.md console rule 1). Only the drive's normal commands.
 *
 * READ IT LIKE THIS. "oh_m0 C: e .. f ../<polls> moved <w> ...": e is the host's time across the body (tCold / tWarm). polls 300 and moved 0
 * = the transfer never started (the DPCR store landed first); a small poll count = it ran. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3dpcr5 --disc=xfiles --raw --frames=6000 --quiet=3000`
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
#include "rows.h"
extern "C" void am_flush();
__asm__(".set push\n.set noreorder\n.global am_flush\nam_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache (as at-memctrl4)
struct Ent { Fn fn; const char *name; uint32_t otcN; };
static const Ent ENTS[] = { ROWS };
#define NE (sizeof ENTS / sizeof ENTS[0])
static Row rows[NE][2];

static void __attribute__((noinline)) row(const Ent &en, int how, Row &r) {
    for (int i = 0; i < 64; i++) ((volatile uint32_t *)buf)[i] = 0x5A5A5A5Au;
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF, om = ((uint32_t)&otc[63]) & 0x1FFFFFFF, n = en.otcN ? en.otcN : 1;
    if (how == 0) am_flush();
    const uint16_t s = *T2;
    const uint16_t e = (uint16_t)en.fn(m, dOff, om, n);
    r.e = (uint16_t)e;   /* rs_host times the body as the fuzz host times a case */
    after(r, s);
}

int main() {
    printf("\ncdrom/cd-dma3dpcr5\n");
    printf("DPCR's channel 3 off after a DMA3's CHCR store, swept by what follows it up to the host's Timer 2 read; C cold, W warm.\n");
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
