/*
 * cdrom/cd-dma3wc - what a DMA3 out of the CD costs a word when CD_DELAY bits 0 and 8 bring COM0 in, by COM0 and the read delay (2026-12-15, the CD
 * session; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-dma3com measured a word at 8, 12, 16 and 24 cycles (CD_DELAY's read delay, bit 11 and COM3). Software that sets bits 0 and 8
 * (nugget's tests/cdrom: CD_DELAY 20943h, COM_DELAY 132Ch) adds COM0 - 1 to the read delay, giving costs like 68 a word that were never measured:
 * is it 68, or rounded to a multiple of 8 (72)?
 *
 * WHAT IT DOES. The fuzz host's load (Setloc, ReadN, INT1, Want Data, Pause, INT2) so a sector waits in the FIFO, then per row a 22-word DMA3,
 * unchopped and chopped 2 / 2, with CD_DELAY and COM_DELAY set before the CHCR store and restored after Busy clears: CD_DELAY low half 0943h
 * (read delay 4) and 0953h (5), COM_DELAY low half 1320h + COM0 for COM0 1 2 3 4 5 6 8 12 15; and CD_DELAY 0843h (bits 0 / 8 not both set) beside
 * COM0 12 as the control. Interrupts off, the CD's flags polled, every wait bounded (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "<chcr> <CD_DELAY>: <COM0>:<end>/<left> ..." - cycles from before the CHCR store to Busy seen clear (Timer 2, sysclock),
 * BCR's words left when the CHCR store's routine returned. No assertions - compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3wc --disc --ntsc --frames=20000 --quiet=3000` (or `node tools/hwrunner.js cd-dma3wc --emu --disc`).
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

extern "C" void rn(void);
__asm__(".set push\n.set noreorder\n.balign 16\n.global rn\nrn:\n jr $ra\n nop\n.set pop\n");

static uint32_t buf[64];
struct Row { uint8_t left; uint16_t end; };
#define T2 0x1F801120u

static __attribute__((noinline, aligned(16))) void row(uint32_t ch, Row *r) {
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF;
    write32(0x1F8010B0, dst); write32(0x1F8010B4, 22);
    uint32_t s, bcr; const uint32_t fn = (uint32_t)rn;
    __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n lhu %0, 0x1120($t8)\n sw %2, 0x10B8($t8)\n"
                     " jalr %3\n nop\n"
                     " lw %1, 0x10B4($t8)\n nop\n .set reorder\n"
                     : "=&r"(s), "=&r"(bcr) : "r"(ch), "r"(fn)
                     : "t8", "ra", "memory");
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { }
    const uint16_t f = *(volatile uint16_t *)T2;
    r->left = (uint8_t)(bcr & 0xFF); r->end = (uint16_t)(f - s);
}

static uint32_t used = 16, lba = 100, fails = 0;
static bool need() {
    if (used < 16) { used++; return true; }
    uint32_t r = load(lba++); used = 1;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}

static const uint32_t CH[2] = { 0x11000000u, 0x11110100u };
static const uint16_t CDV[3] = { 0x0943, 0x0953, 0x0843 };
static const uint8_t C0[9] = { 1, 2, 3, 4, 5, 6, 8, 12, 15 };

int main() {
    printf("\ncdrom/cd-dma3wc\n");
    printf("A 22-word DMA3 out of the CD FIFO by COM0 with CD_DELAY bits 0 and 8 set.\n");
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
    const uint32_t cd0 = read32(0x1F801018), com0 = read32(0x1F801020);
    printf("Init INT%u/INT%u, Setmode INT%u, CD_DELAY %08x COM_DELAY %08x BIOS_DELAY %08x DPCR %08x\n", i3, i2, sm, cd0, com0, read32(0x1F801010), read32(0x1F8010F0));
    static Row rr[2][3][9];
    Row sc;
    for (int c = 0; c < 2; c++)
        for (int v = 0; v < 3; v++)
            for (int k = 0; k < 9; k++) {
                if (v == 2 && C0[k] != 12) continue;
                if (!need()) goto out;
                const uint32_t cdv = (cd0 & 0xFFFF0000u) | CDV[v], cmv = (com0 & 0xFFFF0000u) | 0x1320u | C0[k];
                row(0, &sc);   /* no transfer: the row's code into the cache */
                write32(0x1F801018, cdv); write32(0x1F801020, cmv);
                row(CH[c], &rr[c][v][k]);
                write32(0x1F801018, cd0); write32(0x1F801020, com0);
            }
out:
    write32(0x1F801018, cd0); write32(0x1F801020, com0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int c = 0; c < 2; c++)
        for (int v = 0; v < 3; v++) {
            printf("%08x %04x:", CH[c], CDV[v]);
            for (int k = 0; k < 9; k++) { if (v == 2 && C0[k] != 12) continue; printf(" %u:%u/%u", C0[k], rr[c][v][k].end, rr[c][v][k].left); }
            printf("\n");
        }
    printf("\nDone.\n");
    for (;;) {}
}
