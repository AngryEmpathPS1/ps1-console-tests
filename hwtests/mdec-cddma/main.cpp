/*
 * mdec/mdec-cddma - a CD sector's DMA3 out of the data FIFO while the MDEC's DMA0 / DMA1 run: does it finish, and when (2026-12-11,
 * the MDEC session; GPT N10's first distilled motif, from AngryEmpath's MDEC player; the owner is AngryEmpath).
 *
 * WHY. The player (ps1-mdec-player, str-player.cpp, serviceSector / dataReady) pulls each STR sector out of the CD's FIFO by hand, a
 * byte at a time, because "a CD-ROM DMA competing with the MDEC transfers does not complete on hardware" - and holds a sector in the
 * drive's buffer until the MDEC slice in flight lands, which its comment says is what Sony's libraries do in 24-bit mode. STATUS has
 * DMA3 beside the MDEC's channels as unmeasured, and this core arbitrates the three channels by DPCR priority and finishes every one.
 *
 * WHAT IT DOES. A data disc, Setmode 80h; for each row one sector loaded into the buffer (Setloc, ReadN, INT1, Want Data, Pause, INT2:
 * cd-dma3start's load), the MDEC reset with its tables, then a 15 bpp (or 24 bpp) decode of 8 DC-only macroblocks (the command and
 * DMA0 of its padded words, DMA1 in blocks of 32 to RAM, the player's CHCRs 01000201h / 01000200h) and a 512-word DMA3 (CHCR
 * 11000000h, the sector) started in one of these orders:
 *   A  DMA3 alone (the control)
 *   B  the command, DMA0, DMA1, then DMA3 at once (the player's frame start, had it used DMA3)
 *   C  DMA3, then the command, DMA0, DMA1 at once
 *   D  as B, DMA3 started once DMA1's MADR has moved 256 words (a slice under way)
 *   E  DMA1 armed with no command (waiting on a request that never comes), then DMA3
 *   F  the command and DMA0 only (DMA1 never armed: the output FIFO fills and the decode stops), then DMA3
 *   G  as B at 24 bpp
 * then every channel polled, bounded at LIMIT cycles. Each row three times (three sectors). Interrupts off, every wait bounded
 * (console rule 1); a channel still busy at the bound is stopped and the CD reset to its next load.
 *
 * READ IT LIKE THIS. `B r0: d3 <end>/<words> d1 <end>/<words> d0 <end> st <MDEC status>` - end = cycles from the first start to Busy seen
 * clear (STUCK = still busy at the bound), d3 words = the last sector word written (SyncMode 0 leaves MADR alone), d1 words = how far its MADR moved; D prints s3, when its DMA3 began. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js mdec-cddma --disc --settle=600 --ntsc --frames=8000 --quiet=3000`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>
#include <mdec.h>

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
    idx(0); *CD3 = 0x00;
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

#define DMA0_MADR 0x1F801080
#define DMA0_BCR  0x1F801084
#define DMA0_CHCR 0x1F801088
#define DMA1_MADR 0x1F801090
#define DMA1_BCR  0x1F801094
#define DMA1_CHCR 0x1F801098
#define DMA3_MADR 0x1F8010B0
#define DMA3_BCR  0x1F8010B4
#define DMA3_CHCR 0x1F8010B8
#define DPCR      0x1F8010F0
#define MDEC_STAT 0x1F801824
#define BUSY      0x01000000u
#define LIMIT     3000000u
#define MBS       8

static uint32_t in[64];
static uint32_t out[MBS * 192];
static uint32_t sector[512];

static int build() {
    uint16_t *hw = (uint16_t *)in;
    int h = 0;
    for (int b = 0; b < MBS * 6; b++) { hw[h++] = (1 << 10) | ((b * 37 + 11) & 0x1FF); hw[h++] = 0xFE00; }
    int w = h / 2;
    while (w & 31) in[w++] = 0xFE00FE00;
    return w;
}
static void resetMdec() {
    mdec_ctrl(1u << 31);
    read32(MDEC_STAT); read32(MDEC_STAT); read32(MDEC_STAT);
    mdec_ctrl(0x60000000);
}
static void stopAll() {
    write32(DMA0_CHCR, read32(DMA0_CHCR) & ~BUSY);
    write32(DMA1_CHCR, read32(DMA1_CHCR) & ~BUSY);
    write32(DMA3_CHCR, read32(DMA3_CHCR) & ~BUSY);
}

struct Res { uint32_t e3, w3, e1, w1, e0, st, s3; };
static Res res[7][3];
static const char NAMES[] = "ABCDEFG";

static void startMdec(int w, bool rgb24, bool dma1) {
    write32(DMA0_MADR, (uint32_t)in & 0xFFFFFF);
    write32(DMA0_BCR, ((w / 32) << 16) | 32);
    write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF);
    write32(DMA1_BCR, ((MBS * (rgb24 ? 192 : 128) / 32) << 16) | 32);
    write32(MDEC_CMD, (1u << 29) | ((rgb24 ? 2u : 3u) << 27) | (w & 0xFFFF));
    write32(DMA0_CHCR, 0x01000201);
    if (dma1) write32(DMA1_CHCR, 0x01000200);
}
static void startDma3() {
    write32(DMA3_MADR, (uint32_t)sector & 0xFFFFFF);
    write32(DMA3_BCR, 512);
    write32(DMA3_CHCR, 0x11000000u);
}

static void row(int r, int k, int w) {
    Res &o = res[r][k];
    for (int i = 0; i < MBS * 192; i++) out[i] = 0xA5A5A5A5u;
    for (int i = 0; i < 512; i++) sector[i] = 0xA5A5A5A5u;
    resetMdec();
    clk = 0; lastT = readTimer(2);
    const uint32_t t0 = now();
    const bool rgb24 = r == 6;
    bool armed3 = false;
    switch (r) {
        case 0: startDma3(); armed3 = true; break;
        case 1: case 6: startMdec(w, rgb24, true); startDma3(); armed3 = true; break;
        case 2: startDma3(); startMdec(w, false, true); armed3 = true; break;
        case 3: startMdec(w, false, true); break;
        case 4: write32(DMA1_MADR, (uint32_t)out & 0xFFFFFF); write32(DMA1_BCR, (4 << 16) | 32); write32(DMA1_CHCR, 0x01000200); startDma3(); armed3 = true; break;
        case 5: startMdec(w, false, false); startDma3(); armed3 = true; break;
    }
    o.e3 = o.e1 = o.e0 = 0;
    uint32_t t, s3 = 0;
    for (;;) {
        t = now() - t0;
        if (!armed3 && (read32(DMA1_MADR) - ((uint32_t)out & 0xFFFFFF)) >= 256 * 4) { s3 = now() - t0; startDma3(); armed3 = true; continue; }
        const uint32_t c3 = read32(DMA3_CHCR), c1 = read32(DMA1_CHCR), c0 = read32(DMA0_CHCR);
        if (armed3 && !o.e3 && !(c3 & BUSY)) o.e3 = t;
        if (!o.e1 && !(c1 & BUSY)) o.e1 = t;
        if (!o.e0 && !(c0 & BUSY)) o.e0 = t;
        if (o.e3 && o.e1 && o.e0) break;
        if (t > LIMIT) break;
    }
    o.w3 = 0;   /* SyncMode 0 leaves MADR alone (psx-spx "DMA"): count the words the transfer wrote */
    for (int i = 0; i < 512; i++) if (sector[i] != 0xA5A5A5A5u) o.w3 = i + 1;
    o.s3 = s3;
    o.w1 = (read32(DMA1_MADR) - ((uint32_t)out & 0xFFFFFF)) / 4;
    o.st = read32(MDEC_STAT);
    if (!armed3) o.w3 = 0xFFFF;
    stopAll();
}

static void pr(uint32_t e) { if (e) printf(" %u", (unsigned)e); else printf(" STUCK"); }

int main() {
    printf("\nmdec/mdec-cddma\n");
    printf("A 512-word DMA3 out of the CD FIFO beside the MDEC's DMA0 / DMA1 (8 DC-only macroblocks); per row: d3 end/words,\n");
    printf("d1 end/words, d0 end, MDEC status. Cycles from the first start. Needs a data disc. No assertions.\n\n");
    mdec_reset();
    mdec_quantTable(quant, true);
    mdec_idctTable(idct);
    const int w = build();
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(DPCR, read32(DPCR) | 0x00008088);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, DPCR %08x, %d input words\n", i3, i2, sm, (unsigned)read32(DPCR), w);
    uint32_t lba = 300, fails = 0;
    for (int k = 0; k < 3; k++)
        for (int r = 0; r < 7; r++) {
            const uint32_t f = load(lba++);
            if (f) { fails++; printf("load %u failed at step %u\n", (unsigned)(lba - 1), (unsigned)f); res[r][k].st = 0xFFFFFFFF; if (fails > 4) goto done; continue; }
            row(r, k, w);
        }
done:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int r = 0; r < 7; r++)
        for (int k = 0; k < 3; k++) {
            const Res &o = res[r][k];
            printf("%c r%d:", NAMES[r], k); if (r == 3) printf(" s3 %u", (unsigned)o.s3); printf(" d3"); pr(o.e3); printf("/%u d1", (unsigned)o.w3); pr(o.e1); printf("/%u d0", (unsigned)o.w1); pr(o.e0);
            printf(" st %08x\n", (unsigned)o.st);
        }
    mdec_reset();
    printf("\nmdec/mdec-cddma: Done.\n");
    for (;;) VSync(0);
}
