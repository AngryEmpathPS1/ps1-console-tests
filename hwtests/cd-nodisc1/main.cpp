/*
 * cdrom/cd-nodisc1 - WHICH COMMANDS A DRIVE WITH NO DISC REFUSES (queue session, 2026-12-22)
 *
 * WHY. hwtests/cd-setfilter1: with no disc the SCPH-101 and 5501 refuse Setfilter and Demute (INT5 01h 80h) and take Setmode and Getparam; the core's planner took all four. This asks every
 * command that does not move the head, once each after an Init, so the planner's list is the drive's and not a guess.
 *
 *   C cc p..  INTi b.. [then INTj b..]     the command, its parameters, its first answer, and a second one if it comes within a second (Init, GetID)
 * Getstat, Setloc, Mute, Demute, Setfilter, Setmode, Getparam, GetlocL, GetlocP, GetTN, GetTD, GetID. (SetSession, GetQ and ReadTOC are left out: they move the head.)
 * NO DISC in the drive (with one the rows are the disc's). No assertions.
 * THE RULE: `node tools/hwrunner.js cd-nodisc1 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define CD_IDX  0x1F801800
#define CD_R1   0x1F801801
#define CD_R2   0x1F801802
#define CD_R3   0x1F801803
static inline void cdIndex(int i) { write8(CD_IDX, i); }
static void wait(int n) { for (volatile int i = 0; i < n * 100; i++) {} }
static int waitInt(int ms) {
    for (int i = 0; i < ms * 40; i++) {
        cdIndex(1); int f = read8(CD_R3) & 7;
        if (f == 1 || f == 4) { cdIndex(1); f = read8(CD_R3) & 7; }
        if (f) return f;
        wait(1);
    }
    return 0;
}
static int drainResp(uint8_t* out, int max) {
    int n = 0;
    cdIndex(1);
    while ((read8(CD_IDX) & 0x20) && n < max) { out[n++] = read8(CD_R1); }
    return n;
}
static void ackAll() { cdIndex(1); write8(CD_R3, 0x1F); }
static void cmd(int c) { cdIndex(0); write8(CD_R1, c); }
static void param(int p) { cdIndex(0); write8(CD_R2, p); }
static void clearParams() { cdIndex(1); write8(CD_R3, 0x40); }

struct Ans { int i, n; uint8_t b[16]; };
static void take(Ans* a, int ms) { a->i = waitInt(ms); a->n = a->i ? drainResp(a->b, 16) : 0; ackAll(); wait(50); }
struct C { uint8_t c, n, p[3], two; };
int main() {
    static const C L[14] = { { 0x0A, 0, { 0 }, 1 }, { 0x01, 0, { 0 }, 0 }, { 0x02, 3, { 0x00, 0x02, 0x00 }, 0 }, { 0x0B, 0, { 0 }, 0 }, { 0x0C, 0, { 0 }, 0 }, { 0x0D, 2, { 1, 5, 0 }, 0 },
        { 0x0E, 1, { 0x20 }, 0 }, { 0x0F, 0, { 0 }, 0 }, { 0x10, 0, { 0 }, 0 }, { 0x11, 0, { 0 }, 0 }, { 0x13, 0, { 0 }, 0 }, { 0x14, 1, { 0x01 }, 0 }, { 0x1A, 0, { 0 }, 1 }, { 0x01, 0, { 0 }, 0 } };
    static Ans r[14][2];
    printf("\ncdrom/cd-nodisc1\n");
    printf("Each command that does not move the head, once, with no disc in. No assertions.\n\n");
    EnterCriticalSection();
    cdIndex(1); write8(CD_R3, 0x1F); clearParams(); write8(CD_R2, 0x1F);
    for (int k = 0; k < 14; k++) {
        clearParams();
        for (int i = 0; i < L[k].n; i++) param(L[k].p[i]);
        cmd(L[k].c); take(&r[k][0], 500);
        r[k][1].i = 0; if (L[k].two && r[k][0].i == 3) take(&r[k][1], 2000);
    }
    cdIndex(0);
    ExitCriticalSection();
    for (int k = 0; k < 14; k++) {
        printf("C %02X", L[k].c); for (int i = 0; i < L[k].n; i++) printf(" %02X", L[k].p[i]);
        printf("  INT%d", r[k][0].i); for (int i = 0; i < r[k][0].n; i++) printf(" %02X", r[k][0].b[i]);
        if (L[k].two) { printf("  then INT%d", r[k][1].i); for (int i = 0; i < r[k][1].n; i++) printf(" %02X", r[k][1].b[i]); }
        printf("\n");
    }
    printf("cdrom/cd-nodisc1: Done.\n");
    for (;;) VSync(0);
}
