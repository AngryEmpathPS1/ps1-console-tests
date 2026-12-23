/*
 * cdrom/cd-regs1 - THE CD INTERRUPT-ENABLE REGISTER READ BACK, WHICH MASKS LET AN ERROR (INT5) THROUGH, AND SETFILTER'S TWO BYTES (queue session, 2026-12-22; mutation batch 6c's
 * survivors cd-irqenable-writemask - three bits kept of five - and cd-setfilter-channel-source - the channel taken from the file byte. No gate printed either.)
 *
 *   IRQEN w r       1F801802h index 1 written, read back at 1F801803h index 0 (psx-spx: bits 0-4, 5-7 read 1)
 *   INT5 m i s      the enable at m, a Setfilter with no parameters (refused: INT5): the flag's INT number, and I_STAT bit 2, cleared before it (did the interrupt reach the CPU)
 *   SETF f c        Setfilter f c, then Getparam (0Fh): INT number, stat, mode, 00h, file, channel
 * Init first, as in cd-param1. No command here reads or seeks. The enable is put back to 1Fh. No assertions.
 * THE RULE: `node tools/hwrunner.js cd-regs1 --emu --lock` first. Flag reads as psx-spx "Unstable IRQ Flag polling"; every wait bounded.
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

#define I_STAT 0x1F801070
static void enable(int m) { cdIndex(1); write8(CD_R2, m); }
int main() {
    static const uint8_t EW[10] = { 0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x18, 0x1F, 0xE0, 0xFF };
    static const uint8_t EM[8] = { 0x1F, 0x07, 0x05, 0x04, 0x02, 0x01, 0x18, 0x00 };
    static const uint8_t FC[4][2] = { { 0x01, 0x05 }, { 0x05, 0x01 }, { 0xA5, 0x3C }, { 0x00, 0x00 } };
    uint8_t er[10], b[16], gp[4][16]; int fi[8], is[8], gf[4], gn[4];
    printf("\ncdrom/cd-regs1\n");
    printf("The CD interrupt enable read back; which enables pass an INT5; Setfilter's file and channel through Getparam. No assertions.\n\n");
    EnterCriticalSection();
    cdIndex(1); write8(CD_R3, 0x1F); clearParams();
    for (int i = 0; i < 10; i++) { enable(EW[i]); cdIndex(0); er[i] = read8(CD_R3); }
    enable(0x1F);
    cmd(0x0A); int f = waitInt(500); drainResp(b, 16); ackAll(); f = waitInt(2000); drainResp(b, 16); ackAll(); wait(50);
    for (int i = 0; i < 8; i++) {
        enable(EM[i]); write32(I_STAT, ~4u);
        cmd(0x0D); fi[i] = waitInt(500); wait(2); is[i] = (read32(I_STAT) >> 2) & 1;
        drainResp(b, 16); ackAll(); clearParams(); wait(50); write32(I_STAT, ~4u);
    }
    enable(0x1F);
    for (int i = 0; i < 4; i++) {
        param(FC[i][0]); param(FC[i][1]); cmd(0x0D); waitInt(500); drainResp(b, 16); ackAll(); wait(50);
        cmd(0x0F); gf[i] = waitInt(500); gn[i] = drainResp(gp[i], 16); ackAll(); wait(50);
    }
    write32(I_STAT, ~4u); cdIndex(0);
    ExitCriticalSection();
    for (int i = 0; i < 10; i++) printf("IRQEN w=%02X r=%02X\n", EW[i], er[i]);
    for (int i = 0; i < 8; i++) printf("INT5 m=%02X i=%d s=%d\n", EM[i], fi[i], is[i]);
    for (int i = 0; i < 4; i++) { printf("SETF f=%02X c=%02X INT%d", FC[i][0], FC[i][1], gf[i]); for (int k = 0; k < gn[i]; k++) printf(" %02X", gp[i][k]); printf("\n"); }
    printf("cdrom/cd-regs1: Done.\n");
    (void)f;
    for (;;) VSync(0);
}
