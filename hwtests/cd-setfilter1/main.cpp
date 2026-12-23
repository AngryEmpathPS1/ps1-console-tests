/*
 * cdrom/cd-setfilter1 - WHAT SETFILTER ANSWERS, AND WHETHER IT IS KEPT, WITH AND WITHOUT A DISC (queue session, 2026-12-22)
 *
 * WHY. hwtests/cd-regs1: after Setfilter 01 05, Getparam gives 01 05 on a console with a disc (SCPH-9001) and 00 00 on two without one (SCPH-101, 5501); the drive programs SC430934 and
 * SC430916 do the same both ways. The core's planner answers 00 00 always and takes the Setfilter always. That test did not print Setfilter's own reply.
 *
 *   INIT i b..  j b..      Init's two answers (INT number, bytes)
 *   SF f c i b..           Setfilter f c: its answer; then GP i b.. Getparam's
 *   SM m i b..             Setmode m: its answer (a command that needs no disc, for comparison); then GP
 *   DM i b..               Demute (0Ch), the same
 * No command here reads or seeks. No assertions: a disc in the drive or not decides the rows, so say which.
 * THE RULE: `node tools/hwrunner.js cd-setfilter1 --emu --lock [--disc]` first.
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
static void take(Ans* a, int ms) { a->i = waitInt(ms); a->n = drainResp(a->b, 16); ackAll(); wait(50); }
static void show(const char* t, const Ans* a) { printf("%s%d", t, a->i); for (int k = 0; k < a->n; k++) printf(" %02X", a->b[k]); }
int main() {
    static const uint8_t FC[3][2] = { { 0x01, 0x05 }, { 0xA5, 0x3C }, { 0x00, 0x00 } };
    static const uint8_t SM[2] = { 0x08, 0x20 };
    static Ans in[2], sf[3], g[3], sm[2], h[2], dm;
    printf("\ncdrom/cd-setfilter1\n");
    printf("Setfilter's answer, and what Getparam says after it. No assertions.\n\n");
    EnterCriticalSection();
    cdIndex(1); write8(CD_R3, 0x1F); clearParams(); write8(CD_R2, 0x1F);
    cmd(0x0A); take(&in[0], 500); take(&in[1], 2000);
    for (int i = 0; i < 3; i++) { param(FC[i][0]); param(FC[i][1]); cmd(0x0D); take(&sf[i], 500); clearParams(); cmd(0x0F); take(&g[i], 500); }
    for (int i = 0; i < 2; i++) { param(SM[i]); cmd(0x0E); take(&sm[i], 500); clearParams(); cmd(0x0F); take(&h[i], 500); }
    cmd(0x0C); take(&dm, 500);
    cdIndex(0);
    ExitCriticalSection();
    show("INIT ", &in[0]); show("  then ", &in[1]); printf("\n");
    for (int i = 0; i < 3; i++) { printf("SF %02X %02X", FC[i][0], FC[i][1]); show("  INT", &sf[i]); show("  GP INT", &g[i]); printf("\n"); }
    for (int i = 0; i < 2; i++) { printf("SM %02X", SM[i]); show("  INT", &sm[i]); show("  GP INT", &h[i]); printf("\n"); }
    show("DM INT", &dm); printf("\n");
    printf("cdrom/cd-setfilter1: Done.\n");
    for (;;) VSync(0);
}
