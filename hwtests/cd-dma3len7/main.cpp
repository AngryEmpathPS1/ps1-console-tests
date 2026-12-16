/*
 * cdrom/cd-dma3len7 - one unchopped DMA3 out of the CD timed three ways, by length and COM0, with CD_DELAY bits 0 and 8 set (2026-12-15, the CD
 * session; the owner is AngryEmpath).
 *
 * WHY. Two tests time the same DMA3 (CD_DELAY 00020943h, read delay 4, bits 0 and 8 set) and read about 6 cycles apart on the SCPH-7001:
 * hwtests/cd-dma3wc2's 22-word row at COM0 4 (a jump to a cached routine and a BCR read after the CHCR store, then the Busy poll) and
 * hwtests/cd-dma3len2's rows at COM0 5, L 24-256 (a Timer 2 read 4 nops after the CHCR store, then the Busy poll). wc2's COM0 sweep says a piece
 * of n words pays 4n - 1 recoveries of COM0 - 1; len2's rows sit flat ~6 above that at every length. Is the difference the instrument (what the
 * CPU does right after the CHCR store), COM0, the COM_DELAY fields the two set differently (COM2: 1 in len2, 3 in wc2), or the length?
 *
 * WHAT IT DOES. The fuzz host's load (Setloc, ReadN, INT1, Want Data, Pause, INT2) so a sector waits in the FIFO, then per row one unchopped DMA3
 * (CHCR 11000000h) of L words (8, 16, 22, 32, 48, 64) with CD_DELAY low half 0943h and COM_DELAY low half (COM2 << 8) | 1020h | COM0, COM0 1, 5,
 * 12 and COM2 1 and 3, set before the CHCR store and restored after Busy clears, timed by one of three instruments:
 *   W  - wc2's: Timer 2, the CHCR store, a jump to a cached routine and back, a BCR read, then the Busy poll.
 *   N  - len2's: Timer 2, the CHCR store, 4 nops, Timer 2 (a), then the Busy poll.
 *   P  - Timer 2, the CHCR store, then at once the Busy poll.
 * Each row's code runs once with no transfer first (into the cache); 2 rounds. Interrupts off, the CD's flags polled, every wait bounded
 * (CLAUDE.md console rule 1).
 *
 * READ IT LIKE THIS. "<inst> C<COM2> L<L> r<round>: <COM0>:<a>/<p> ..." - p = cycles from before the CHCR store to Busy seen clear (Timer 2,
 * sysclock); a = W: BCR's words left after the routine returned, N: cycles to the timer read 4 nops after the store, P: 0. No assertions -
 * compare against your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3len7 --disc --ntsc --frames=20000 --quiet=3000` (or `node tools/hwrunner.js cd-dma3len7 --emu --disc`).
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

static uint32_t buf[128];
struct Row { uint16_t a, p; };
#define T2 0x1F801120u

/* One DMA3 of len words, timed by instrument k (0 W, 1 N, 2 P); ch 0 runs the code with no transfer. */
static __attribute__((noinline, aligned(16))) void row(int k, uint32_t ch, uint32_t len, Row *r) {
    const uint32_t dst = (uint32_t)buf & 0x1FFFFFFF;
    write32(0x1F8010B0, dst); write32(0x1F8010B4, len);
    uint32_t s, a = 0; const uint32_t fn = (uint32_t)rn;
    if (k == 0) {
        __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n lhu %0, 0x1120($t8)\n sw %2, 0x10B8($t8)\n"
                         " jalr %3\n nop\n"
                         " lw %1, 0x10B4($t8)\n nop\n .set reorder\n"
                         : "=&r"(s), "=&r"(a) : "r"(ch), "r"(fn)
                         : "t8", "ra", "memory");
        a &= 0xFF;
    } else if (k == 1) {
        uint32_t e;
        __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n lhu %0, 0x1120($t8)\n sw %2, 0x10B8($t8)\n"
                         " nop\n nop\n nop\n nop\n"
                         " lhu %1, 0x1120($t8)\n nop\n .set reorder\n"
                         : "=&r"(s), "=&r"(e) : "r"(ch)
                         : "t8", "memory");
        a = (uint16_t)(e - s);
    } else {
        __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n lhu %0, 0x1120($t8)\n sw %1, 0x10B8($t8)\n .set reorder\n"
                         : "=&r"(s) : "r"(ch)
                         : "t8", "memory");
    }
    for (uint32_t n = 0; (read32(0x1F8010B8) & 0x01000000) && n < 100000; n++) { }
    const uint16_t f = *(volatile uint16_t *)T2;
    if (read32(0x1F8010B8) & 0x01000000) write32(0x1F8010B8, 0);   /* still busy at the bound: stop it */
    r->a = (uint16_t)a; r->p = (uint16_t)(f - s);
}

static uint32_t used = 512, lba = 100, fails = 0;
static bool need(uint32_t words) {
    if (used + words <= 512) { used += words; return true; }
    uint32_t r = load(lba++); used = words;
    if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); return fails <= 3; }
    return true;
}

#define NI 3
#define NC2 2
#define NL 6
#define NK 3
#define NR 2
static const char IN[NI] = { 'W', 'N', 'P' };
static const uint8_t C2[NC2] = { 1, 3 };
static const uint8_t LL[NL] = { 8, 16, 22, 32, 48, 64 };
static const uint8_t C0[NK] = { 1, 5, 12 };
static Row rr[NR][NI][NC2][NL][NK];

int main() {
    printf("\ncdrom/cd-dma3len7\n");
    printf("One unchopped DMA3 out of the CD FIFO by instrument (W N P), COM2, length and COM0, CD_DELAY bits 0 and 8 set.\n");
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
    Row sc;
    for (int r = 0; r < NR; r++)
        for (int i = 0; i < NI; i++)
            for (int c = 0; c < NC2; c++)
                for (int l = 0; l < NL; l++)
                    for (int k = 0; k < NK; k++) {
                        if (!need(LL[l])) goto out;
                        const uint32_t cdv = (cd0 & 0xFFFF0000u) | 0x0943u, cmv = (com0 & 0xFFFF0000u) | ((uint32_t)C2[c] << 8) | 0x1020u | C0[k];
                        row(i, 0, LL[l], &sc);   /* no transfer: the row's code into the cache */
                        write32(0x1F801018, cdv); write32(0x1F801020, cmv);
                        row(i, 0x11000000u, LL[l], &rr[r][i][c][l][k]);
                        write32(0x1F801018, cd0); write32(0x1F801020, com0);
                    }
out:
    write32(0x1F801018, cd0); write32(0x1F801020, com0);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int i = 0; i < NI; i++)
        for (int c = 0; c < NC2; c++)
            for (int l = 0; l < NL; l++)
                for (int r = 0; r < NR; r++) {
                    printf("%c C%u L%u r%d:", IN[i], C2[c], LL[l], r);
                    for (int k = 0; k < NK; k++) printf(" %u:%u/%u", C0[k], rr[r][i][c][l][k].a, rr[r][i][c][l][k].p);
                    printf("\n");
                }
    printf("\nDone.\n");
    for (;;) {}
}
