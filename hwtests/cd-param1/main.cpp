/*
 * cdrom/cd-param1 - THE PARAMETER FIFO'S "NOT FULL" BIT, AND GETPARAM'S FIELDS (queue session, 2026-12-21; mutation batch 5's
 * cd-stat-prmwrdy-limit and cd-getparam-field-order: two mutants (PRMWRDY clearing at 15 entries; Getparam's mode byte in the second slot) that no
 * gate noticed - nothing printed either on a console).
 *
 *   A  "PRM <n> idx=<status>" after n parameter writes (n = 0..16, no command sent): 1F801800h bit 4 PRMWRDY should read 1 until the sixteenth
 *      byte is in and 0 after it (psx-spx "Parameter fifo not full"), then "PRM cleared" after GetFIFO's clear (index 1, 1F801803h bit 6).
 *   B  Init, then Getparam (0Fh): INT3 stat, mode, 00h, file, channel; Setmode 80h, Getparam again (mode 80h: the double-speed bit); Setmode 00h.
 *      "GP <n> INT<k> b0 .. b4".  Setmode / Getparam move no motor.
 * THE RULE: run it on the core first: `node tools/hwrunner.js cd-param1 --emu --lock`. Flag reads as psx-spx "Unstable IRQ Flag polling"; every wait bounded.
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

int main() {
    printf("\ncdrom/cd-param1\n");
    printf("Parameter FIFO not-full bit after 0..16 writes; Getparam's fields. No assertions.\n\n");
    EnterCriticalSection();
    cdIndex(1); write8(CD_R3, 0x1F);
    clearParams();
    for (int n = 0; n <= 16; n++) {
        if (n) param(n);
        cdIndex(0);
        printf("PRM %d idx=%02X bit4=%d\n", n, read8(CD_IDX), (read8(CD_IDX) >> 4) & 1);
    }
    clearParams(); cdIndex(0);
    printf("PRM cleared idx=%02X bit4=%d\n", read8(CD_IDX), (read8(CD_IDX) >> 4) & 1);

    uint8_t b[16];
    cmd(0x0A);                                            /* Init */
    int f = waitInt(500); int n = drainResp(b, 16); ackAll();
    printf("INIT first INT%d (%d bytes)\n", f, n);
    f = waitInt(2000); n = drainResp(b, 16); ackAll();
    printf("INIT second INT%d (%d bytes)\n", f, n);
    for (int r = 0; r < 3; r++) {
        if (r == 1) { param(0x80); cmd(0x0E); f = waitInt(500); n = drainResp(b, 16); ackAll(); printf("SETMODE 80 INT%d (%d bytes)\n", f, n); }
        if (r == 2) { param(0x00); cmd(0x0E); f = waitInt(500); n = drainResp(b, 16); ackAll(); printf("SETMODE 00 INT%d (%d bytes)\n", f, n); }
        cmd(0x0F);
        f = waitInt(500);
        if (!f) { printf("GP %d timeout\n", r); continue; }
        n = drainResp(b, 16); ackAll();
        printf("GP %d INT%d", r, f); for (int i = 0; i < n; i++) printf(" %02X", b[i]); printf("\n");
    }
    ExitCriticalSection();
    printf("cdrom/cd-param1: Done.\n");
    for (;;) VSync(0);
}
