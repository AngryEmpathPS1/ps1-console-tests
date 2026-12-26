/*
 * sio/pad-ack-joint-ana - pad-ack-joint with the DualShock in ANALOG mode: eight /ACKs of one poll on one timeline (2026-12-26, zero-reach)
 *
 * WHY. pad-ack-joint on the SCPH-9001 (2026-12-25) shows a DualShock's rule in digital mode: /ACK k comes at the last /ACK + C[k] + n x 234.7 cycles, the first of them at least M[k] behind the byte's last edge (98.6% of 2,880
 * /ACKs, experiments/zr/ports/tickfit.js). In analog mode a poll has eight, and only separate histograms (pad-ack-hist-analog). A game with sticks polls this way.
 *
 * WHAT IT DOES. Puts the pad in analog mode by command (43h, 44h 01h, 43h), then for G = 0, 17, 34, 68, 102, 680 more cycles before each write 96 polls 01 42 00 x 7, every byte's write and /ACK from byte 1's write on Timer 2; then puts
 * the pad back in digital mode, unlocked. One line a poll: G | A1 | W2 A2 | ... | W8 A8; -1 never. No assertions. THE RULE (hwtests/README.md): run here first. Port 1: a DualShock; say which.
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
#define NG 6
#define NA 8

static const int GAPS[NG] = { 0, 17, 34, 68, 102, 680 };
static int16_t ev[NG][REPS][2 * NA];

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
static void begin() {
    write16(JOY_CTRL, 0x0040); write16(JOY_MODE, 0x000D); write16(JOY_BAUD, 0x0088); write16(JOY_CTRL, 0x0000);
    wait(20000);
    write16(JOY_CTRL, 0x0003);
    wait(1500);
}
static int command(const uint8_t* tx, int n, uint8_t* rx) {
    begin();
    int b = 0;
    for (; b < n; b++) {
        while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
        write16(JOY_CTRL, 0x0013);
        const uint16_t t0 = t2();
        write8(JOY_DATA, tx[b]);
        if (untilSet(0x02, t0) >= 0) rx[b] = read8(JOY_DATA); else rx[b] = 0xEE;
        if (b < n - 1 && untilSet(0x80, t0) < 0) { b++; break; }
        untilClear(0x80, t0);
        wait(400);
    }
    write16(JOY_CTRL, 0x0000);
    wait(2000);
    return b;
}
static void poll(int g, int16_t* e) {
    static const uint8_t tx[NA] = { 0x01, 0x42, 0, 0, 0, 0, 0, 0 };
    for (int i = 0; i < 2 * NA; i++) e[i] = -1;
    begin();
    uint16_t t0 = 0;
    for (int b = 0; b < NA; b++) {
        while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
        write16(JOY_CTRL, 0x0013);
        const uint16_t tw = t2();
        if (b == 0) t0 = tw;
        write8(JOY_DATA, tx[b]);
        e[2 * b] = (uint16_t)(tw - t0);
        const int a = untilSet(0x80, t0);
        if (a < 0) break;
        e[2 * b + 1] = a;
        if (untilClear(0x80, t0) < 0) break;
        wait(400 + GAPS[g]);
    }
    write16(JOY_CTRL, 0x0000);
}
static void showReply(const char* what, const uint8_t* rx, int n, int acked) {
    printf("  %s:", what); for (int i = 0; i < n; i++) printf(" %02x", rx[i]); printf("  (%d bytes acknowledged)\n", acked);
}

int main() {
    printf("\nsio/pad-ack-joint-ana\n");
    printf("Port 1's DualShock put in analog mode by command, 01 42 and seven 00, G more cycles before each write; %d polls each.\n", REPS);
    printf("One line a poll: G | A1 | W2 A2 | ... | W8 A8 - cycles from byte 1's write; -1 never. No assertions - say which pad was in port 1.\n\n");
    const uint16_t prevT2 = initTimer(2, 0);
    EnterCriticalSection();
    static const uint8_t enter[9] = { 0x01, 0x43, 0x00, 0x01, 0x00, 0, 0, 0, 0 };
    static const uint8_t analog[9] = { 0x01, 0x44, 0x00, 0x01, 0x03, 0x00, 0x00, 0x00, 0x00 };
    static const uint8_t digital[9] = { 0x01, 0x44, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00 };
    static const uint8_t leave[9] = { 0x01, 0x43, 0x00, 0x00, 0x5A, 0x5A, 0x5A, 0x5A, 0x5A };
    static const uint8_t pollTx[9] = { 0x01, 0x42, 0, 0, 0, 0, 0, 0, 0 };
    uint8_t r[8][9]; int a[8];
    a[0] = command(enter, 5, r[0]); a[1] = command(analog, 9, r[1]); a[2] = command(leave, 9, r[2]); a[3] = command(pollTx, 9, r[3]);
    for (int g = 0; g < NG; g++) for (int i = 0; i < REPS; i++) poll(g, ev[g][i]);
    a[4] = command(enter, 9, r[4]); a[5] = command(digital, 9, r[5]); a[6] = command(leave, 9, r[6]); a[7] = command(pollTx, 5, r[7]);
    ExitCriticalSection();
    restoreTimer(2, prevT2);
    showReply("43h enter config", r[0], 5, a[0]); showReply("44h analog, locked", r[1], 9, a[1]); showReply("43h exit config", r[2], 9, a[2]); showReply("42h poll (ID 73h = analog)", r[3], 9, a[3]);
    for (int g = 0; g < NG; g++)
        for (int i = 0; i < REPS; i++) {
            const int16_t* e = ev[g][i];
            printf("%3d | %d", GAPS[g], e[1]);
            for (int b = 1; b < NA; b++) printf(" | %d %d", e[2 * b], e[2 * b + 1]);
            printf("\n");
        }
    printf("put back (replies):\n");
    showReply("43h enter config", r[4], 9, a[4]); showReply("44h digital, unlocked", r[5], 9, a[5]); showReply("43h exit config", r[6], 9, a[6]); showReply("42h poll (ID 41h = digital)", r[7], 5, a[7]);
    printf("\nsio/pad-ack-joint-ana: Done.\n");
    for (;;) VSync(0);
}
