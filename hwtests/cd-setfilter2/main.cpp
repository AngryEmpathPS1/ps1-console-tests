/*
 * cdrom/cd-setfilter2 - WHAT CLEARS SETFILTER'S TWO BYTES (queue session, 2026-12-22)
 *
 * WHY. hwtests/cd-regs1 and cd-setfilter1: Getparam gives back Setfilter's file and channel. Whether an Init or a Stop clears them, no document in reach says, and a fixed Getparam shows it.
 *
 *   F <what>  before INT3 b..  after INT3 b..      Setfilter A5 3C, Getparam; the command (none, Init 0Ah, Stop 08h, Setmode 00h); Getparam again
 * A disc in the drive (with none Setfilter is refused: cd-nodisc1). No assertions. THE RULE: `node tools/hwrunner.js cd-setfilter2 --emu --lock --disc` first.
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
    static const uint8_t W[4] = { 0x00, 0x0A, 0x08, 0x0E };
    static Ans x, y, g[4], h[4];
    printf("\ncdrom/cd-setfilter2\n");
    printf("What clears the filter Getparam shows. No assertions.\n\n");
    EnterCriticalSection();
    cdIndex(1); write8(CD_R3, 0x1F); clearParams(); write8(CD_R2, 0x1F);
    cmd(0x0A); take(&x, 500); take(&y, 4000);
    for (int k = 0; k < 4; k++) {
        clearParams(); param(0xA5); param(0x3C); cmd(0x0D); take(&x, 500);
        cmd(0x0F); take(&g[k], 500);
        if (W[k] == 0x0E) param(0x00);
        if (W[k]) { cmd(W[k]); take(&x, 500); if (W[k] != 0x0E) take(&y, 4000); }
        cmd(0x0F); take(&h[k], 500);
    }
    cmd(0x0A); take(&x, 500); take(&y, 4000);
    cdIndex(0);
    ExitCriticalSection();
    for (int k = 0; k < 4; k++) { printf("F %02X", W[k]); show("  before INT", &g[k]); show("  after INT", &h[k]); printf("\n"); }
    printf("cdrom/cd-setfilter2: Done.\n");
    for (;;) VSync(0);
}
