/*
 * cdrom/cd-nodisc2 - A DRIVE WITH NO DISC: BAD PARAMETERS, AND HOW LONG INIT'S SECOND ANSWER TAKES (queue session, 2026-12-22)
 *
 * WHY. hwtests/cd-nodisc1 gave the list of commands refused with 80h (disc missing). Two things a fix of the core's planner has to choose are not in it: which error wins when the
 * parameters are wrong too (80h, 10h or 20h), and when Init completes with no disc to spin up.
 *
 *   P cc p..  INTi b..     one command with bad or missing parameters (Setloc FF FF FF, Setloc of one byte, Setfilter of none, GetTD FF, Mute with one byte)
 *   INIT k  ack=a second=b     Init three times: hblanks (Timer 1, 15.6 kHz) from the write to INT3 and to INT2, and the stat each carried
 * NO DISC in the drive. No assertions. THE RULE: `node tools/hwrunner.js cd-nodisc2 --emu --lock` first.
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
#define T1_CNT 0x1F801110
#define T1_MODE 0x1F801114
static uint32_t total; static uint16_t lastT;
static void tick() { uint16_t n = (uint16_t)read32(T1_CNT); total += (uint16_t)(n - lastT); lastT = n; }
static int waitInt(int ms) {                                   /* ms, by hblanks: about 15.7 a millisecond */
    uint32_t t0 = total;
    do {
        cdIndex(1); int f = read8(CD_R3) & 7;
        if (f == 1 || f == 4) { cdIndex(1); f = read8(CD_R3) & 7; }
        tick();
        if (f) return f;
    } while (total - t0 < (uint32_t)ms * 16);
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

struct P { uint8_t c, n, p[3]; };
int main() {
    static const P L[5] = { { 0x02, 3, { 0xFF, 0xFF, 0xFF } }, { 0x02, 1, { 0x00 } }, { 0x0D, 0, { 0 } }, { 0x14, 1, { 0xFF } }, { 0x0B, 1, { 0x00 } } };
    static uint8_t r[5][16], s1[3][16], s2[3][16]; int ri[5], rn[5], i1[3], i2[3]; uint32_t t1[3], t2[3];
    printf("\ncdrom/cd-nodisc2\n");
    printf("No disc: bad parameters, and Init's two answers timed in hblanks. No assertions.\n\n");
    EnterCriticalSection();
    write32(T1_MODE, 0x100); lastT = (uint16_t)read32(T1_CNT);
    cdIndex(1); write8(CD_R3, 0x1F); clearParams(); write8(CD_R2, 0x1F);
    for (int k = 0; k < 3; k++) {
        clearParams(); tick(); uint32_t t0 = total;
        cmd(0x0A); i1[k] = waitInt(1000); t1[k] = total - t0; drainResp(s1[k], 16); ackAll();
        i2[k] = waitInt(5000); t2[k] = total - t0; drainResp(s2[k], 16); ackAll(); wait(500);
    }
    for (int k = 0; k < 5; k++) {
        clearParams(); for (int i = 0; i < L[k].n; i++) param(L[k].p[i]);
        cmd(L[k].c); ri[k] = waitInt(500); rn[k] = ri[k] ? drainResp(r[k], 16) : 0; ackAll(); wait(50);
    }
    clearParams(); cdIndex(0);
    ExitCriticalSection();
    for (int k = 0; k < 3; k++) printf("INIT %d  ack=%u INT%d %02X  second=%u INT%d %02X\n", k, (unsigned)t1[k], i1[k], s1[k][0], (unsigned)t2[k], i2[k], s2[k][0]);
    for (int k = 0; k < 5; k++) { printf("P %02X", L[k].c); for (int i = 0; i < L[k].n; i++) printf(" %02X", L[k].p[i]); printf("  INT%d", ri[k]); for (int i = 0; i < rn[k]; i++) printf(" %02X", r[k][i]); printf("\n"); }
    printf("cdrom/cd-nodisc2: Done.\n");
    for (;;) VSync(0);
}
