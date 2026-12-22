/*
 * sio1/sio1-ctrl2 - SIO1 CTRL BIT 7 AGAINST THE BAUD FACTOR (queue session, 2026-12-21; the follow-up to hwtests/sio1-ctrl1, whose first console
 * run found the core's CTRL mask 1FAFh wrong on three consoles: with MODE as the runner left it, CTRL = 0080h read back 0000h and 1FAFh read back
 * 1F2Fh on the 7001, 7502 and 9001, where the core reads 0080h and 1FAFh).
 * psx-spx "SIO_CTRL": "7  Unknown? (read/write-able when FACTOR non-zero) (otherwise always zero)" - FACTOR is MODE bits 0-1 (0 stop, 1 MUL1, 2 MUL16,
 * 3 MUL64). nocash's DIAG write test (the core's M202: 1FAFh reads back) probably ran with a factor set. Nothing is connected; interrupts off.
 *   C2 mode=<m> w=<w> r=<r>   MODE = m, then CTRL = w (0080h, 1FAFh, 1FBFh, FFFFh, 0000h first), read back; CTRL written 0 after each
 * m = 0000h (factor 0), 0001h, 0002h, 0003h, 004Eh (8N1, MUL16), 004Dh (MUL1). No assertions. THE RULE: `node tools/hwrunner.js sio1-ctrl2 --emu --lock`.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define SIO_MODE 0x1F801058u
#define SIO_CTRL 0x1F80105Au

int main() {
    printf("\nsio1/sio1-ctrl2\n");
    printf("SIO1 CTRL bit 7 against MODE's baud factor (no cable)\n\n");
    EnterCriticalSection();
    const uint16_t mode0 = read16(SIO_MODE), ctrl0 = read16(SIO_CTRL);   /* the runner talks over this port: put back as found */
    static const uint16_t modes[6] = { 0x0000, 0x0001, 0x0002, 0x0003, 0x004E, 0x004D };
    static const uint16_t ws[5] = { 0x0000, 0x0080, 0x1FAF, 0x1FBF, 0xFFFF };
    for (int m = 0; m < 6; m++) {
        for (int i = 0; i < 5; i++) {
            write16(SIO_CTRL, 0);
            write16(SIO_MODE, modes[m]);
            write16(SIO_CTRL, ws[i]);
            const uint16_t r = read16(SIO_CTRL);
            write16(SIO_CTRL, 0);
            printf("C2 mode=%04x w=%04x r=%04x\n", (unsigned)modes[m], (unsigned)ws[i], (unsigned)r);
        }
    }
    write16(SIO_MODE, mode0); write16(SIO_CTRL, ctrl0);
    ExitCriticalSection();
    printf("\nsio1/sio1-ctrl2: Done.\n");
    for (;;) VSync(0);
    return 0;
}
