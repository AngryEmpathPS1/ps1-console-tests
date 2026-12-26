/*
 * gpu/vbl-irq-edge - where in the line does the VBlank interrupt come? (2026-12-25, zero-reach; experiments/findings2/time/WORK.md 3)
 *
 * WHY. gpustat31, vblank-edge and gpu-timing measure VBlank to the line; nobody has the cycle within the line. psx-spx gives lines only; PCSX-Redux raises it on its own "hsync" count, DuckStation at
 * the line's change, the MiSTer core at a dot of the line it chose by looking at games. A program that waits for VBlank and then counts cycles starts from this place.
 *
 * WHAT IT DOES. Interrupts off. Timer 0 runs on the system clock with sync mode 1 (it starts at 0 once a line, by the HBlank), so its value is the place in the line. One loop in the cache reads a register
 * and then Timer 0 until the register changes: the change lies between the last value of the old state and the first of the new one. The loop drifts against the frame, so 64 frames close in on it:
 * "between a and b" is the greatest of the old side and the least of the new side; a > b means the place itself moves by a - b. Even and odd frames (the two fields of an
 * interlaced picture) are kept apart.
 *   IRQ0   I_STAT bit 0
 *   BIT31  GPUSTAT bit 31, forty lines into the picture (GPUSTAT is read through the bus: later by that)
 *   HBL    Timer 1 counting HBlanks: its next tick
 *   WRAP   Timer 0 itself: where it goes back to 0 (the ruler's own zero, and the longest value it reaches)
 * for the display's bottom edge Y2 = 256 and 200, 320 and 640 dots, not interlaced and interlaced (480i).
 * No assertions. THE RULE (hwtests/README.md): run here first.
 */
#include <common.h>
#include <psxapi.h>
#include <gpu.h>
#include <io.h>

#define I_STAT 0x1F801070u
#define I_MASK 0x1F801074u
#define T0C 0x1F801100u
#define T0M 0x1F801104u
#define T1C 0x1F801110u
#define T1M 0x1F801114u
#define GPUSTAT 0x1F801814u
typedef unsigned long long u64;
extern "C" u64 watch(uint32_t addr, uint32_t mask, uint32_t turns);

static int pal;
struct Edge { int hiOld, loNew, n, hist[4]; };
static void clear(Edge& e) { e.hiOld = -1; e.loNew = 99999; e.n = 0; }
static void put(Edge& e, u64 r) {
    const int o = (int)(uint16_t)r, w = (int)(uint16_t)(r >> 32);
    if (w == 0xFFFF || o > w) return;                       /* never changed, or the line ended between the two */
    if (o > e.hiOld) e.hiOld = o;
    if (w < e.loNew) e.loNew = w;
    e.n++;
}
static void show(const char* what, const char* disp, const Edge* e, const char* a, const char* b) {
    printf("=> %s %s", what, disp);
    for (int i = 0; i < 2; i++) { if (e[i].n) printf("  %s: between %d and %d (%d)", i ? b : a, e[i].hiOld, e[i].loNew, e[i].n); else printf("  %s: none", i ? b : a); }
    printf("\n");
}
static int vbl() { write32(I_STAT, ~1u); for (int i = 0; i < 400000; i++) if (read32(I_STAT) & 1) return 1; return 0; }
static void lines(int n) { const uint16_t t = read16(T1C); for (int i = 0; i < 400000 && (uint16_t)(read16(T1C) - t) < n; i++) {} }

static void display(uint32_t mode, uint32_t y2, const char* name) {
    Edge irq[2], b31[2], hbl[2], wrap[2]; int longest = 0, field[2] = { 0, 0 };
    writeGP1(8, mode); writeGP1(7, 16u | (y2 << 10));
    for (int i = 0; i < 3; i++) if (!vbl()) { printf("=> IRQ0  %s: no VBlank\n", name); return; }
    for (int i = 0; i < 2; i++) { clear(irq[i]); clear(b31[i]); clear(hbl[i]); clear(wrap[i]); }
    for (int i = 0; i < 65; i++) {                          /* the first brings the code in */
        write32(I_STAT, ~1u);
        const u64 r = watch(I_STAT, 1, 120000);
        field[i & 1] += (read32(GPUSTAT) >> 13) & 1;
        if (i) put(irq[i & 1], r);
        lines(70);
        const u64 h = watch(T1C, 1, 2000); if (i) put(hbl[i & 1], h);
        const u64 g = watch(GPUSTAT, 0x80000000u, 2000); if (i) put(b31[i & 1], g);
        for (int k = 0; k < 2000 && read16(T0C) < 2050; k++) {}
        const u64 w = watch(T0C, 0x800, 2000); const int o = (int)(uint16_t)w; if (i && o > longest) longest = o;
    }
    show("IRQ0 ", name, irq, "even", "odd");
    printf("     GPUSTAT bit 13 right behind it: even %d of 33, odd %d of 32\n", field[0], field[1]);
    show("HBL  ", name, hbl, "even", "odd");
    if (!(mode & 0x20)) show("BIT31", name, b31, "even", "odd");
    printf("=> WRAP  %s  Timer 0's longest value %d\n", name, longest);
}

int main() {
    printf("\ngpu/vbl-irq-edge\n");
    printf("the place of the VBlank interrupt in its line, in cycles of Timer 0 (0 once a line). No assertions.\n");
    initVideo(320, 240);
    EnterCriticalSection();
    pal = (read32(GPUSTAT) >> 20) & 1;
    const uint32_t mask = read32(I_MASK), p = pal ? 0x08u : 0; const uint16_t m0 = read16(T0M), m1 = read16(T1M);
    write32(I_MASK, 0);
    write16(T1M, 0x0100); write16(T0M, 0x0003);             /* Timer 1: HBlanks. Timer 0: system clock, sync mode 1 */
    printf("%s\n", pal ? "PAL" : "NTSC");
    for (int pass = 0; pass < 2; pass++) {
        printf("\npass %d\n", pass);
        display(p | 0x01, 256, "320      Y2 256"); display(p | 0x01, 200, "320      Y2 200"); display(p | 0x03, 256, "640      Y2 256");
        display(p | 0x25, 256, "320 480i Y2 256"); display(p | 0x27, 256, "640 480i Y2 256");
    }
    writeGP1(8, p | 0x01); writeGP1(7, pal ? (35u | (291u << 10)) : (16u | (256u << 10)));
    write16(T0M, m0); write16(T1M, m1);
    write32(I_STAT, ~1u);
    write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\ngpu/vbl-irq-edge: Done.\n");
    for (;;) VSync(0);
}
