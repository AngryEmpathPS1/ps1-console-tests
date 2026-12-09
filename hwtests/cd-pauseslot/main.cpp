/*
 * cdrom/cd-pauseslot - after the fuzz host's load (ReadN, INT1, Want Data, Pause, INT2), which sector the host's buffer pointer sees,
 * word by word, as the paused drive holds (2026-12-07, the CD session, for main's SCPH-7001 scoreboard work; the owner is AngryEmpath).
 *
 * WHY. On the SCPH-7001 the r3 CD cases' DMA3s read a sector 1 to 6 BEFORE the one Setloc named, at the same offset in the sector,
 * varying run to run (modelscore verbose, rounds cdE x4, experiments/fuzz-all/scoreboard/cd7001); the core always reads the target.
 * The drive's program announces the target itself (docs/DRIVE-PROGRAM.md 6.2, "equal: this sector is the first delivered"); the
 * host reads the data much later, after the Pause's INT2 and the host's 200,000-cycle setup. While it holds, the program jumps
 * back a track a turn and the decoder rewrites its buffer, so the host pointer's slot can hold another sector by then. Here the
 * core rewrites that slot ~50 ms after INT2 (scratch/cd7/sec4.js); the console's cases read it within ~7 ms. This test reads the slot
 * a word at a time on a clock to give the console's timeline.
 *
 * WHAT IT DOES. Init, Setmode 80h (double speed, 2,048 bytes), then for each target LBA (each after the one before, as the fuzz host's
 * cases follow each other): Setloc, ReadN, the INT1 (acknowledged), Want Data off then on, Pause, its INT2 - the fuzz host's own
 * cdLoad - then the data FIFO's 512 words (four byte reads each), word k at INT2 + k x 8,467 cycles (0.25 ms; 128 ms in all).
 * Interrupts off, the CD's flags polled (a 1 or 4 read again), every wait bounded (CLAUDE.md console rule 1). Only the drive's
 * normal commands.
 *
 * READ IT LIKE THIS. Per row: "L<lba>: INT1 <cycles from ReadN> pause-INT2 <cycles from Pause> late <worst cycles a read came late>" then the 512 words, 16 a line; the words are matched
 * offline against The X-Files Disc 1's user data at the same offset (experiments/cd7/slotread.js): which sector the slot held
 * at each moment. Words 0 and 1 come from the host FIFO's 8 bytes, filled at Want Data. No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-pauseslot --disc=xfiles --ntsc --frames=9000 --quiet=6000`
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

#define NROW 10
#define NW 512
#define STEP 8467u                     /* 0.25 ms at 33.8688 MHz */
static const uint32_t LBAS[NROW] = { 270, 141, 530, 80, 50, 255, 228, 34, 565, 485 };   /* r3's and the retrial's, -1 / -2 seen there */
static uint32_t words[NROW][NW];
static uint32_t tInt1[NROW], tPause[NROW], late[NROW]; static uint8_t fail[NROW];

static uint32_t load(int row, uint32_t lba) {
    const uint32_t a = lba + 150; const uint8_t loc[3] = { bcd(a / 4500), bcd((a / 75) % 60), bcd(a % 75) };
    idx(0); *CD3 = 0x00;
    if (cmd(0x02, loc, 3) != 3) return 1;
    const uint32_t t0 = now();
    if (cmd(0x06, 0, 0) != 3) return 2;
    if (waitInt(135476000u) != 1) return 3;
    tInt1[row] = now() - t0;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0); *CD3 = 0x00; *CD3 = 0x80;
    const uint32_t t1 = now();
    if (cmd(0x09, 0, 0) != 3) return 4;
    if (waitInt(67738000u) != 2) return 5;
    const uint32_t t2 = now();
    tPause[row] = t2 - t1;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0);
    if (!(*CD0 & 0x40)) return 6;
    uint32_t worst = 0;
    for (int k = 0; k < NW; k++) {
        const uint32_t due = t2 + (uint32_t)k * STEP;
        while (now() < due) {}
        const uint32_t l = now() - due; if (l > worst) worst = l;
        const uint32_t b0 = *CD2, b1 = *CD2, b2 = *CD2, b3 = *CD2;
        words[row][k] = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
    }
    late[row] = worst;
    idx(0); *CD3 = 0x00;
    return 0;
}

int main() {
    printf("\ncdrom/cd-pauseslot\n");
    printf("After Setloc / ReadN / INT1 / Want Data / Pause / INT2, the data FIFO a word every 0.25 ms from INT2 (512 words).\n");
    printf("Needs The X-Files (USA) Disc 1. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(338690000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u\n", i3, i2, sm);
    for (int r = 0; r < NROW; r++) fail[r] = (uint8_t)load(r, LBAS[r]);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int r = 0; r < NROW; r++) {
        if (fail[r]) { printf("L%u: failed at step %u\n", LBAS[r], fail[r]); continue; }
        printf("L%u: INT1 %u pause-INT2 %u late %u\n", LBAS[r], tInt1[r], tPause[r], late[r]);
        for (int k = 0; k < NW; k += 16) {
            printf("w%03u", k);
            for (int j = 0; j < 16; j++) printf(" %08x", words[r][k + j]);
            printf("\n");
        }
    }
    printf("\nDone.\n");
    for (;;) {}
}
