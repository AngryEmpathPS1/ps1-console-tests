/*
 * cdrom/cd-rr-reads - Ridge Racer's (USA) first load, its reads replayed: when does a ReadN after a short jump catch its sector, and when does it go round? (the CD session, 2026-12-23)
 *
 * WHY. The SCPH-7501's six boots of the game lose 0-3 turns of the disc over its first load, the emulator 2-8 (STATUS "Ridge Racer's first load on the 7501"): its last hop comes down 2.3-2.9
 * sectors before LBA 478, 238 and 494, inside the decoder's blind of 3.0, which cd-seek-phase 1-3 back at both speeds - for SeekLs of 6-18 sectors. These are ReadNs behind jumps of
 * +46 and -26 tracks, and nothing has measured those.
 *
 * WHAT IT DOES. Double speed. A chain: ReadN of LBA 16, 18, 22 (one sector each), 478 (16), 238 (240), 494 (8), each ended by a Pause, with the game's own pauses between the commands
 * (experiments/jr/rrload.js, draw 3). Part A: the chain 30 times as it is. Part B: the chain with 0, 4 ... 60 ms more before the Setloc of 478, of 238 and of 494, one of them at a time.
 * Any disc does: only the sector numbers count. Ordinary reads, no raw servo command.
 *
 * READ IT LIKE THIS. "A <n> :" then for each read <ReadN to its first INT1>/<ReadN to its Pause>, ms x 10. "B <LBA> +<ms> :" the same. A turn is ~63 ms there; a miss costs two. A hit's first
 * sector minus a miss's says the catch; the wait at which one becomes the other is the edge, and the emulator's own edge beside it says how many ms the core is off. No assertions.
 * THE RULE: run it here first: `node hwtests/run.js cd-rr-reads --disc=xfiles --settle=600 --frames=40000 --quiet=20000`.
 */
#define CDSEEKFAR_NO_MAIN
#include "../cd-jump-ctx/main.cpp"

static const uint32_t MS = 33869u;
static void untilCyc(uint32_t t0, uint32_t cyc) { while (now() - t0 < cyc) {} }
/* the game's: LBA, sectors, 0.1 ms from the last Pause to the Setloc, from it to the Setmode, from that to the ReadN */
struct Rd { uint16_t lba, n, gap, sm, rd; };
static const Rd RD[6] = { { 16, 1, 3000, 11, 9 }, { 18, 1, 345, 12, 12 }, { 22, 1, 346, 14, 11 }, { 478, 16, 407, 222, 10 }, { 238, 240, 526, 92, 12 }, { 494, 8, 3034, 168, 18 } };
static uint32_t first[6], whole[6];
static void chain(int extraAt, uint32_t extraMs) {
    uint32_t tp = now();
    for (int i = 0; i < 6; i++) {
        untilCyc(tp, RD[i].gap * MS / 10u + (i == extraAt ? extraMs * MS : 0));
        const uint32_t ts = now(); setloc(RD[i].lba);
        untilCyc(ts, RD[i].sm * MS / 10u);
        const uint32_t tm = now(); setmode(0x80);
        untilCyc(tm, RD[i].rd * MS / 10u);
        const uint32_t t0 = now(); first[i] = whole[i] = 0;
        command(0x06);
        if (waitInt(3) != 3) { drain(); ackAll(); tp = now(); continue; }
        drain(); ackAll();
        for (int k = 0; k < RD[i].n; k++) { if (waitInt(1) != 1) { drain(); ackAll(); break; } if (!k) first[i] = now() - t0; drain(); ackAll(); }
        tp = now(); whole[i] = tp - t0;
        command(0x09);
        if (waitInt(3) == 3) { drain(); ackAll(); waitInt(2); }
        drain(); ackAll();
    }
}
static void row() { for (int i = 0; i < 6; i++) printf(" %u/%u", (unsigned)(first[i] / (MS / 10u)), (unsigned)(whole[i] / (MS / 10u))); printf("\n"); }
int main() {
    printf("\ncdrom/cd-rr-reads\n");
    printf("Ridge Racer's first load, its reads replayed at double speed: ReadN to the first INT1 / to its Pause, 0.1 ms, for LBA 16 18 22\n");
    printf("478 238 494. A: as the game sends them, 30 times. B: with more ms before one Setloc. No assertions.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    uint16_t prev = initTimer(2, 2);
    lastT = readTimer(2); clk8 = 0;
    command(0x0A); waitInt(3); drain(); ackAll(); waitInt(2); drain(); ackAll();   /* Init */
    simple(0x0C);                                                                   /* Demute */
    setmode(0x80);
    chain(-1, 0);                                                                   /* one chain to spin up, not printed */
    for (int r = 0; r < 30; r++) { chain(-1, 0); printf("A %d :", r); row(); }
    for (int a = 3; a < 6; a++) for (uint32_t w = 0; w <= 60; w += 4) { chain(a, w); printf("B %d +%u :", (int)RD[a].lba, (unsigned)w); row(); }
    restoreTimer(2, prev);
    ExitCriticalSection();
    printf("\nwaits that ran out: %d\n", timeouts);
    printf("\ncdrom/cd-rr-reads: Done.\n");
    for (;;) VSync(0);
}
