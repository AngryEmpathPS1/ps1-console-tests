/*
 * sio/sio0-parity1 - SIO0'S PARITY-ERROR BIT (STAT.3) AND WHAT A CTRL ACKNOWLEDGE DOES TO IT (2026-12-20, the tooling session; main's ask after
 * mutation batch 4: the mutant sio0-ack-keeps-bit3 - the acknowledge (CTRL bit 4) no longer clearing STAT.3 - was killed by the `state` gate
 * alone). src/psx.js models STAT.3 only as the acknowledge's mask `~(JOY_STAT_IRQ | 0x0008)`; nothing there ever SETS it (no parity model).
 * psx-spx: JOY_MODE bit 4 parity enable, bit 5 parity type (0 even, 1 odd); JOY_STAT bit 3 "RX Parity Error"; JOY_CTRL bit 4 acknowledges
 * bits 3, 4, 5 and 9 of JOY_STAT. A pad answers with no parity bit, so a console that checks one may flag every byte - or none.
 *
 * WHAT IT DOES. The controller poll 01 42 00 00 00 on port 1 (the kernel's), for JOY_MODE = 000Dh (8 bit, no parity), 001Dh (even), 003Dh (odd),
 * 250 kHz, interrupts off. After each byte's RX arrives and 3,000 cycles more (past its /ACK), JOY_STAT is read (S), then JOY_CTRL is
 * written with the acknowledge bit (1013h) and JOY_STAT is read again (A). JOY_STAT is masked to its bits 0-3 and 9 (TX ready 1, RX not
 * empty, TX ready 2, parity error, IRQ): the /ACK level and the baud timer are timing.
 *   "SIO0 <par> b<i> tx=<hex> rx=<hex|--> S=<hex> A=<hex>"     par: N none, E even, O odd
 * No assertions; a port with no controller prints no RX and S/A of an idle port. THE RULE: `node tools/hwrunner.js sio0-parity1 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define JOY_DATA 0x1F801040
#define JOY_STAT 0x1F801044
#define JOY_MODE 0x1F801048
#define JOY_CTRL 0x1F80104A
#define JOY_BAUD 0x1F80104E
#define T2_COUNT 0x1F801120

static inline uint16_t t2() { return read16(T2_COUNT); }
static void wait(int cycles) { const uint16_t t0 = t2(); while ((uint16_t)(t2() - t0) < cycles) {} }

int main() {
    printf("\nsio/sio0-parity1\n");
    printf("JOY_STAT bits 0-3 and 9 after each byte of a controller poll, before and after the CTRL acknowledge, with JOY_MODE parity off / even / odd.\n\n");
    EnterCriticalSection();
    write16(0x1F801124, 0x0000);                      /* Timer 2: the system clock */
    static const uint8_t tx[5] = { 0x01, 0x42, 0x00, 0x00, 0x00 };
    static const uint16_t modes[3] = { 0x000D, 0x001D, 0x003D };
    static const char par[3] = { 'N', 'E', 'O' };
    for (int p = 0; p < 3; p++) {
        write16(JOY_CTRL, 0x0040);
        write16(JOY_MODE, modes[p]);
        write16(JOY_BAUD, 0x0088);
        write16(JOY_CTRL, 0x0000);
        wait(30000);
        write16(JOY_CTRL, 0x1003);
        wait(1500);
        for (int b = 0; b < 5; b++) {
            while (read32(JOY_STAT) & 2) (void)read8(JOY_DATA);
            write16(JOY_CTRL, 0x1013);
            write8(JOY_DATA, tx[b]);
            int rx = -1;
            const uint16_t t0 = t2();
            while ((uint16_t)(t2() - t0) < 4000) if (read32(JOY_STAT) & 2) { rx = read8(JOY_DATA); break; }
            wait(3000);
            const uint32_t s = read32(JOY_STAT) & 0x20F;
            write16(JOY_CTRL, 0x1013);
            const uint32_t a = read32(JOY_STAT) & 0x20F;
            if (rx >= 0) printf("SIO0 %c b%d tx=%02X rx=%02X S=%03X A=%03X\n", par[p], b + 1, tx[b], rx, (unsigned)s, (unsigned)a);
            else printf("SIO0 %c b%d tx=%02X rx=-- S=%03X A=%03X\n", par[p], b + 1, tx[b], (unsigned)s, (unsigned)a);
            if (rx < 0) break;
        }
        write16(JOY_CTRL, 0x0000);
    }
    write16(JOY_MODE, 0x000D);
    ExitCriticalSection();
    printf("sio/sio0-parity1: Done.\n");
    for (;;) VSync(0);
}
