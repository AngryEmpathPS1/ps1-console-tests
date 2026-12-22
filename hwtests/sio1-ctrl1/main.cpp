/*
 * sio1/sio1-ctrl1 - SIO1's CTRL, MODE AND BAUD AS READ BACK (queue session, 2026-12-21; main's order after mutation batch 5: the thin kill
 * sio1-ctrl-writemask-ack - CTRL's write mask 1FAFh taken as 1FBFh, bit 4 (ACK, a pulse) reading back set - was seen by the `state` gate alone).
 * The core's mask comes from M202 (nocash's DIAG write test reads 1FAFh back: bits 4 and 6 act and read 0, 13-15 are absent). Nothing is
 * connected to the port; the program only writes the registers and reads them back, interrupts off.
 *   CTRL w=<hhhh> r=<hhhh>   write CTRL = w (0000h, FFFFh, each single bit, 1FAFh, 1FBFh, 0040h, 0010h), read it back, then write 0000h
 *   MODE w=<hhhh> r=<hhhh>   MODE (1F801058h, 16 bits): 0000h, FFFFh, single bits 0..8 and 0Fh/5Ah
 *   BAUD w=<hhhh> r=<hhhh>   BAUD (1F80105Eh): 0000h, FFFFh, 0088h, 0100h, 1234h
 *   STAT after CTRL=FFFFh: <hhhhhhhh> & 7 and the CTS / DSR bits are not kept (the line levels change with the port's state)
 * No assertions - compare against your emulator. THE RULE: `node tools/hwrunner.js sio1-ctrl1 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define SIO_MODE 0x1F801058u
#define SIO_CTRL 0x1F80105Au
#define SIO_BAUD 0x1F80105Eu

int main() {
    printf("\nsio1/sio1-ctrl1\n");
    printf("SIO1 CTRL / MODE / BAUD written and read back (no cable)\n\n");
    EnterCriticalSection();
    const uint16_t mode0 = read16(SIO_MODE), ctrl0 = read16(SIO_CTRL), baud0 = read16(SIO_BAUD);   /* the runner talks over this port: put back as found (the first console run lost the 101 with a 0088h guess) */
    static uint32_t ctrls[24]; int nc = 0;
    ctrls[nc++] = 0x0000; ctrls[nc++] = 0xFFFF;
    for (int b = 0; b < 16; b++) ctrls[nc++] = 1u << b;
    ctrls[nc++] = 0x1FAF; ctrls[nc++] = 0x1FBF; ctrls[nc++] = 0x0040; ctrls[nc++] = 0x0010;
    for (int i = 0; i < nc; i++) {
        write16(SIO_CTRL, 0); write16(SIO_CTRL, (uint16_t)ctrls[i]);
        const uint16_t r = read16(SIO_CTRL);
        write16(SIO_CTRL, 0);
        printf("CTRL w=%04x r=%04x\n", (unsigned)ctrls[i], (unsigned)r);
    }
    static const uint16_t modes[13] = { 0x0000, 0xFFFF, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 0x0F, 0x5A };
    for (int i = 0; i < 13; i++) { write16(SIO_MODE, modes[i]); printf("MODE w=%04x r=%04x\n", (unsigned)modes[i], (unsigned)read16(SIO_MODE)); }
    write16(SIO_MODE, mode0);
    static const uint16_t bauds[6] = { 0x0000, 0xFFFF, 0x0088, 0x0100, 0x1234, 0x0001 };
    for (int i = 0; i < 6; i++) { write16(SIO_BAUD, bauds[i]); printf("BAUD w=%04x r=%04x\n", (unsigned)bauds[i], (unsigned)read16(SIO_BAUD)); }
    write16(SIO_BAUD, baud0); write16(SIO_MODE, mode0); write16(SIO_CTRL, ctrl0);
    ExitCriticalSection();
    printf("\nsio1/sio1-ctrl1: Done.\n");
    for (;;) VSync(0);
    return 0;
}
