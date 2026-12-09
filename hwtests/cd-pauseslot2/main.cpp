/*
 * cdrom/cd-pauseslot2 - cd-pauseslot with the read's path: where the read's last jump landed (GetlocP), beside when the paused drive
 * rewrites the host pointer's slot (2026-12-08, the CD session; the owner is AngryEmpath).
 *
 * WHY. hwtests/cd-pauseslot on the SCPH-7001 (STATUS "The program's DADRC 0 at a jump" and "land_fullwin"): after the fuzz host's
 * load the host pointer's slot is rewritten 0.5-1.5 ms after the Pause's INT2 in 21 of 30 rows ("fast") and ~53.5 ms after it in the
 * rest ("slow"), and which form a row takes varies run to run. Under the drive program SC430934 with experiments/land_dadrckeep.js
 * the form is set by one number (scratch/cd7 slottrace, next 218d0190a7 + land_dadrckeep): the program writes DADRC 0 at every jump,
 * so the target sits in ring slot s = target - (the first sector decoded after the read's last jump), and the hold's re-reads
 * after the Pause write slots 0, 1, 2 before its next jump - fast when s <= 2, slow when s is 3-5. There s follows the LBA (five rows
 * fast, five slow at all eight disc angles). This test reads the landing on the console: if the 7001's form sorts by where the read
 * landed, the split is the landing (which varies seek by seek there, STATUS "cd-spinup-phase"); if not, it is in the hold.
 * GetlocL cannot give it: during ReadN the program answers it with an error until the target's INT1 (this test's first version,
 * on the emulator). GetlocP (the subchannel's position) shows the jump back and the landing; the first sector decoded comes a
 * blind after it (~3.5-4 sectors, STATUS "cd-hold-loc").
 *
 * WHAT IT DOES. cd-pauseslot's rows (Setloc, ReadN, INT1, Want Data off / on, Pause, INT2, then the data FIFO a word every 0.25 ms
 * for 512 words), with one addition: from ReadN's INT3 until the position is one to four sectors short of the target, GetlocP every
 * 1 ms. Each LBA twice (20 rows).
 * Interrupts off, the CD's flags polled (a 1 or 4 read again), every wait bounded (CLAUDE.md console rule 1). Only the drive's
 * normal commands.
 *
 * READ IT LIKE THIS. Per row: "L<lba>: INT1 <cycles from ReadN> pause-INT2 <cycles> late <cycles>", then "  locp" and the position
 * changes as t:d (t in 0.1 ms from ReadN, d the position less the target; E an error, I the INT1 met inside a GetlocP), then the 512
 * words 16 a line (experiments/cd7/slotread.js reads them; experiments/cd7/slotsplit.js reads both). No assertions.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-pauseslot2 --disc=xfiles --ntsc --frames=12000 --quiet=9000`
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
static uint32_t unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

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
static void drain() { idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1; }
static uint8_t cmd(uint8_t c, const uint8_t *p, int np, uint32_t limit = 3386880) {
    idx(0); for (int i = 0; i < np; i++) param(p[i]);
    idx(0); *CD1 = c;
    const uint8_t f = waitInt(limit);
    drain();
    ackAll();
    return f;
}

#define NLBA 10
#define NROW 20
#define NW 512
#define NH 40
#define STEP 8467u                     /* 0.25 ms at 33.8688 MHz */
#define MS1 33869u
static const uint32_t LBAS[NLBA] = { 270, 141, 530, 80, 50, 255, 228, 34, 565, 485 };   /* cd-pauseslot's */
static uint32_t words[NROW][NW];
static uint32_t tInt1[NROW], tPause[NROW], late[NROW]; static uint8_t fail[NROW];
static uint32_t hT[NROW][NH]; static int16_t hD[NROW][NH]; static uint8_t nh[NROW];
#define H_ERR (-30000)
#define H_INT1 (-30001)

static void note(int row, uint32_t t, int16_t d) {
    if (nh[row] && hD[row][nh[row] - 1] == d) return;
    if (nh[row] < NH) { hT[row][nh[row]] = t; hD[row][nh[row]] = d; nh[row]++; }
}

/* One GetlocP. Returns 1 if the target's INT1 came first (its stat read and acknowledged; the GetlocP's INT3 then waited for). */
static int locp(int row, uint32_t t0, int32_t lba, int32_t *last) {
    idx(0); *CD1 = 0x11;
    int sawInt1 = 0;
    uint8_t f = waitInt(MS1 * 20);
    if (f == 1) { sawInt1 = 1; tInt1[row] = now() - t0; note(row, tInt1[row], H_INT1); drain(); ackAll(); f = waitInt(MS1 * 20); }
    if (f != 3) { drain(); ackAll(); note(row, now() - t0, H_ERR); return sawInt1; }
    uint8_t r[8]; int n = 0;
    idx(1); while ((*CD0 & 0x20) && n < 8) r[n++] = *CD1;
    drain(); ackAll();
    if (n < 8) { note(row, now() - t0, H_ERR); return sawInt1; }
    const int32_t h = (int32_t)((unbcd(r[5]) * 60 + unbcd(r[6])) * 75 + unbcd(r[7])) - 150;
    *last = h - lba;
    note(row, now() - t0, (int16_t)*last);
    return sawInt1;
}

static uint32_t load(int row, uint32_t lba) {
    const uint32_t a = lba + 150; const uint8_t loc[3] = { bcd(a / 4500), bcd((a / 75) % 60), bcd(a % 75) };
    idx(0); *CD3 = 0x00;
    if (cmd(0x02, loc, 3) != 3) return 1;
    const uint32_t t0 = now();
    if (cmd(0x06, 0, 0) != 3) return 2;
    /* GetlocP every 1 ms while the position is not one to four short of the target (at or past it means a jump back to come) */
    int32_t last = -100000; int got1 = 0;
    for (;;) {
        if (last >= -4 && last <= -1) break;
        if (now() - t0 > 135476000u) return 7;
        const uint32_t ts = now();
        got1 = locp(row, t0, (int32_t)lba, &last);
        if (got1) break;
        while (now() - ts < MS1) {}
    }
    if (!got1) {
        if (waitInt(135476000u) != 1) return 3;
        tInt1[row] = now() - t0;
        drain();
        ackAll();
    }
    idx(0); *CD3 = 0x00; *CD3 = 0x80;
    const uint32_t t1 = now();
    if (cmd(0x09, 0, 0) != 3) return 4;
    if (waitInt(67738000u) != 2) return 5;
    const uint32_t t2 = now();
    tPause[row] = t2 - t1;
    drain();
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
    printf("\ncdrom/cd-pauseslot2\n");
    printf("cd-pauseslot with GetlocP every 1 ms from ReadN until the position is 1-4 short of the target; each LBA twice.\n");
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
    for (int r = 0; r < NROW; r++) fail[r] = (uint8_t)load(r, LBAS[r % NLBA]);
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int r = 0; r < NROW; r++) {
        const uint32_t lba = LBAS[r % NLBA];
        if (fail[r]) { printf("L%u: failed at step %u\n", lba, fail[r]); continue; }
        printf("L%u: INT1 %u pause-INT2 %u late %u\n", lba, tInt1[r], tPause[r], late[r]);
        printf("  locp");
        for (int i = 0; i < nh[r]; i++) {
            const uint32_t t = hT[r][i] / 3387u;
            if (hD[r][i] == H_ERR) printf(" %u:E", t); else if (hD[r][i] == H_INT1) printf(" %u:I", t); else printf(" %u:%d", t, hD[r][i]);
        }
        printf("\n");
        for (int k = 0; k < NW; k += 16) {
            printf("w%03u", k);
            for (int j = 0; j < 16; j++) printf(" %08x", words[r][k + j]);
            printf("\n");
        }
    }
    printf("\nDone.\n");
    for (;;) {}
}
