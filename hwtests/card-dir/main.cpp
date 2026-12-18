/*
 * sio/card-dir - A MEMORY CARD'S DIRECTORY, NAMES ONLY (queue, 2026-12-17, main's writer gate). READ ONLY: the only command sent is 52h
 * ('R'); nothing here can write a card.
 *
 * WHY. tools/consolequeue.js lets a program that WRITES a memory card (card-busy, card-commit, card-io, card-wtime) run only on a card
 * its record in tools/peripherals.json marks "use":"rig", and only when the directory read just before shows no save beyond the
 * record's known list (the 1001's FreePSXBoot): a card nobody has confirmed is never written. This is that directory read.
 *
 * WHAT IT DOES. SIO0 by hand, interrupts off, 250 kHz (JOY_BAUD 88h), as card-fetch: for each port with a card, frames 0 to 15 (frame 0
 * is the header "MC", frames 1 to 15 the directory: psx-spx "Memory Card Data Format"), each read once (three tries if the checksum
 * fails). The data is not printed, only each directory frame's state byte and its file name.
 *
 * WHAT IT PRINTS: "port N: header MC" / "port N: no card (no /ACK to 81h)", then "port N dir F: SS name" - SS the state byte in hex
 * (51h first block of a save, 52h middle, 53h last, A0h free, A1h-A3h deleted), name the save's 21-character file name, 00h or other
 * bytes shown as '.', or "(bad checksum)" when the frame never read clean. Save NAMES only (the game's id, e.g. BASLUS-00067...):
 * no save data, no player's name.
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
#define NBYTES 140
#define LIMIT 300000

static int lastB = 0, lastEnd = -1, lastSum = -1, lastX = -1;   /* the last read's byte count, end byte, card's and our checksums: shown when a frame fails */
static inline uint16_t t2() { return read16(0x1F801120); }
static void wait(int cycles) { const uint16_t t0 = t2(); while ((uint16_t)(t2() - t0) < cycles) { } }

/* One byte: returns the reply (or -1) and whether /ACK came (the card answered). */
static int oneByte(uint8_t tx, int* acked) {
    while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
    write16(JOY_CTRL, 0x1013 | (read16(JOY_CTRL) & 0x2000));
    uint16_t last = t2();
    write8(JOY_DATA, tx);
    int elapsed = 0, low = -1, reply = -1;
    for (;;) {
        const uint32_t st = read32(JOY_STAT);
        const uint16_t now = t2();
        elapsed += (uint16_t)(now - last); last = now;
        if (reply < 0 && (st & 2)) reply = read8(JOY_DATA);
        /* the /ACK pulse (47 cycles) is shorter than one pass of this loop (~57): its level (bit 7) is often missed, so the latch (bit 9)
         * counts too (it needs JOY_CTRL bit 12 on: 1013h / 1003h), as hwtests/card-getid does ("latch only") - card-fetch read official cards' bytes as silent for want of this */
        if (low < 0 && (st & 0x280)) low = elapsed;
        if ((low >= 0 && reply >= 0 && elapsed - low >= 100) || elapsed > LIMIT) break;
    }
    if (reply < 0 && (read32(JOY_STAT) & 2)) reply = read8(JOY_DATA);
    *acked = low >= 0;
    return reply;
}

/* One read of a frame on `port` into data[128]. Returns 1 if the checksum matched, 0 if not, -1 if no card answered. */
static int readFrame(int port, int frame, uint8_t* data) {
    write16(JOY_CTRL, 0x0040);
    write16(JOY_MODE, 0x000D);
    write16(JOY_BAUD, 0x0088);
    write16(JOY_CTRL, 0x0000);
    wait(20000);
    write16(JOY_CTRL, 0x1003 | (port << 13));
    wait(1500);
    const uint8_t msb = (uint8_t)(frame >> 8), lsb = (uint8_t)frame;
    uint8_t x = msb ^ lsb, sum = 0;
    int result = 0, completed = 0;
    for (int b = 0; b < NBYTES; b++) {
        const uint8_t tx = b == 0 ? 0x81 : b == 1 ? 0x52 : b == 4 ? msb : b == 5 ? lsb : 0x00;   /* 52h 'R' only: READ ONLY */
        int ack;
        const int r = oneByte(tx, &ack);
        lastB = b + 1; if (b == NBYTES - 1) lastEnd = r;
        if (b >= 10 && b < 138 && r >= 0) { data[b - 10] = (uint8_t)r; x ^= (uint8_t)r; }
        if (b == 138) sum = (uint8_t)r;
        if (!ack) { if (b == 0) result = -1; else if (b == NBYTES - 1) completed = 1;   /* the end byte has no /ACK of its own */ break; }
        if (b == NBYTES - 1) completed = 1;
    }
    lastSum = sum; lastX = x;
    if (completed) result = (x == sum) ? 1 : 0;
    write16(JOY_CTRL, 0x0000);
    return result;
}

int main() {
    printf("\nsio/card-dir\n");
    printf("A memory card's directory, names only (READ ONLY: the only command sent is 52h).\n");
    printf("There are no assertions.\n\n");
    static uint8_t data[128];
    const uint16_t prevT2 = initTimer(2, 0);
    for (int port = 0; port < 2; port++) {
        for (int f = 0; f <= 15; f++) {
            int ok = 0;
            EnterCriticalSection();
            for (int t = 0; t < 3 && ok != 1 && ok != -1; t++) ok = readFrame(port, f, data);
            ExitCriticalSection();
            if (ok == -1) { printf("port %d: no card (no /ACK to 81h)\n", port + 1); break; }
            if (f == 0) { printf("port %d: header %c%c%s\n", port + 1, data[0] >= 32 && data[0] < 127 ? data[0] : '.', data[1] >= 32 && data[1] < 127 ? data[1] : '.', ok == 1 ? "" : " (bad checksum)"); continue; }
            if (ok != 1) { printf("port %d dir %d: -- (bad checksum; %d bytes, end %02x, card sum %02x, ours %02x)\n", port + 1, f, lastB, lastEnd & 255, lastSum & 255, lastX & 255); continue; }
            char name[22];
            for (int i = 0; i < 21; i++) { const uint8_t c = data[0x0A + i]; name[i] = (c >= 32 && c < 127) ? (char)c : '.'; }
            name[21] = 0;
            printf("port %d dir %d: %02x %s\n", port + 1, f, data[0], name);
        }
    }
    restoreTimer(2, prevT2);
    printf("\nsio/card-dir: Done.\n");
    for (;;) VSync(0);
}
