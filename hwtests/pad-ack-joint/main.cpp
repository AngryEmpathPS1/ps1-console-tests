/*
 * sio/pad-ack-joint - a controller's four /ACKs in ONE poll, on one timeline: what each byte's /ACK is timed from.
 *
 * WHY (zero-reach, 2026-12-17; src/psx.js SIO_ACK_PAD_LO / HI / P, the DualShock's /ACK). pad-ack-gap (the 5501-u2 with a
 * DualShock, 2026-11-12) prints each byte's /ACK as its own histogram: byte 1 never moves with the gap G before its write
 * (mean 1,750-1,780 at every G, two clusters ~180 apart), bytes 2-4 move 1:1 with G and sit on a ~232-cycle comb - a pad
 * that answers on its own ticks, timed from its previous /ACK. A knob core with that comb puts every cluster where the
 * console's is, but the SHARES of the early tick come out wrong (byte 3: 85 / 61 / 66 % early at G 0 / 17 / 34 against the
 * console's 45 / 20 / 27). Separate histograms cannot say what the early tick follows: byte 1's early draw, the previous
 * byte's tick, the time since the previous /ACK ended. This test keeps the poll together.
 *
 * WHAT IT DOES. pad-ack-gap's poll exactly (port 1, 01 42 00 00, 250 kHz, JOY_MODE 0Dh, interrupts off, G more cycles before
 * each byte's write after the last /ACK ended), with every event on one Timer 2 timeline from byte 1's write: each byte's
 * write W, /ACK fall A and /ACK end E. G = 0, 17, 34, 68, 680; 96 polls each.
 *
 * READ IT LIKE THIS. One line a poll: "G  A1 E1 | W2 A2 E2 | W3 A3 E3 | W4 A4 E4" (cycles from byte 1's write; the loop's
 * turn, printed first, is the resolution). A2 - A1, A3 - A2 ... against 232 says whether the ticks run from the previous
 * /ACK; the lines with byte 1 early (A1 < ~1,680) against the late ones say whether the next byte inherits it.
 * No assertions - compare against your emulator, and say which controller was in port 1.
 *
 * THE RULE: run it here first: `node hwtests/run.js pad-ack-joint`. Port 1: a DualShock (the 1001's white PSone one).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

#define JOY_DATA 0x1F801040
#define JOY_STAT 0x1F801044
#define JOY_MODE 0x1F801048
#define JOY_CTRL 0x1F80104A
#define JOY_BAUD 0x1F80104E
#define T2 0x1F801120
#define REPS 96
#define NG 5

static const int GAPS[NG] = { 0, 17, 34, 68, 680 };
static int16_t ev[NG][REPS][12];   /* W A E for bytes 1-4; -1 = never */

static inline uint16_t t2() { return read16(T2); }
static void wait(int cycles) { const uint16_t t0 = t2(); while ((uint16_t)(t2() - t0) < cycles) { } }

static int __attribute__((noinline)) untilSet(uint32_t bit, uint16_t t0) {
    for (int i = 0; i < 2000; i++) if (read32(JOY_STAT) & bit) return (uint16_t)(t2() - t0);
    return -1;
}
static int __attribute__((noinline)) untilClear(uint32_t bit, uint16_t t0) {
    for (int i = 0; i < 4000; i++) if (!(read32(JOY_STAT) & bit)) return (uint16_t)(t2() - t0);
    return -1;
}

static void poll(int g, int16_t* e) {
    static const uint8_t tx[4] = { 0x01, 0x42, 0x00, 0x00 };
    for (int i = 0; i < 12; i++) e[i] = -1;
    write16(JOY_CTRL, 0x0040);
    write16(JOY_MODE, 0x000D);
    write16(JOY_BAUD, 0x0088);
    write16(JOY_CTRL, 0x0000);
    wait(20000);
    write16(JOY_CTRL, 0x0003);
    wait(1500);
    uint16_t t0 = 0;
    for (int b = 0; b < 4; b++) {
        while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
        write16(JOY_CTRL, 0x0013);
        const uint16_t tw = t2();
        if (b == 0) t0 = tw;
        write8(JOY_DATA, tx[b]);
        e[3 * b] = (uint16_t)(tw - t0);
        const int a = untilSet(0x80, t0);
        if (a < 0) break;
        e[3 * b + 1] = a;
        const int r = untilClear(0x80, t0);
        if (r < 0) break;
        e[3 * b + 2] = r;
        wait(400 + GAPS[g]);
    }
    write16(JOY_CTRL, 0x0000);
}

int main() {
    printf("\nsio/pad-ack-joint\n");
    printf("Port 1's controller, 01 42 00 00, G more cycles before each write after the last /ACK ended; %d polls each.\n", REPS);
    printf("One line a poll: G  A1 E1 | W2 A2 E2 | W3 A3 E3 | W4 A4 E4 - cycles from byte 1's write (W1 = 0); -1 never.\n");
    printf("No assertions - compare against your emulator, and say which controller was in port 1.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    uint16_t a = t2();
    for (int i = 0; i < 64; i++) (void)(read32(JOY_STAT) & 0x80000000);
    const uint16_t turn64 = (uint16_t)(t2() - a);
    for (int g = 0; g < NG; g++)
        for (int r = 0; r < REPS; r++) poll(g, ev[g][r]);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    printf("64 JOY_STAT reads: %d cycles\n", turn64);
    for (int g = 0; g < NG; g++)
        for (int r = 0; r < REPS; r++) {
            const int16_t* e = ev[g][r];
            printf("%3d  %d %d | %d %d %d | %d %d %d | %d %d %d\n", GAPS[g], e[1], e[2], e[3], e[4], e[5], e[6], e[7], e[8], e[9],
                   e[10], e[11]);
        }
    printf("\nsio/pad-ack-joint: Done.\n");
    for (;;) VSync(0);
}
