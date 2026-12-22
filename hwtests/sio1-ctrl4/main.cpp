/*
 * sio1/sio1-ctrl4 - WHAT CLEARS SIO1 CTRL BIT 7 WHEN MODE CHANGES? (queue session, 2026-12-21; the follow-up to hwtests/sio1-ctrl3, which measured on the SCPH-7001, 7502
 * and 9001 that CTRL bit 7 set under MODE factor 1 reads 0 after MODE = 0 and STAYS 0 under MODE = 1 again - the bit is not masked at the read, it is cleared.)
 * Is it any MODE write, or only a write that makes the factor 0?  Each row: CTRL = 0; MODE = m1; CTRL = 0080h; MODE = m2; read CTRL.
 *   C4 m1=<m1> m2=<m2> r=<r>   (m1, m2: 0001 / 0002 / 0003 / 004E / 004D / 0000, in the pairs below)
 * No assertions. The runner's MODE / CTRL are put back at the end. THE RULE: `node tools/hwrunner.js sio1-ctrl4 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define SIO_MODE 0x1F801058u
#define SIO_CTRL 0x1F80105Au

int main() {
    printf("\nsio1/sio1-ctrl4\n");
    printf("SIO1 CTRL bit 7 after a MODE change (no cable)\n\n");
    EnterCriticalSection();
    const uint16_t mode0 = read16(SIO_MODE), ctrl0 = read16(SIO_CTRL);
    static const uint16_t pairs[10][2] = { { 1, 1 }, { 1, 2 }, { 1, 3 }, { 2, 1 }, { 3, 2 }, { 0x4E, 0x4E }, { 0x4E, 0x4D }, { 0x4E, 0x0D }, { 0x4D, 0x4E }, { 1, 0x0D } };
    for (int i = 0; i < 10; i++) {
        write16(SIO_CTRL, 0); write16(SIO_MODE, pairs[i][0]); write16(SIO_CTRL, 0x0080); write16(SIO_MODE, pairs[i][1]);
        const uint16_t r = read16(SIO_CTRL);
        write16(SIO_CTRL, 0);
        printf("C4 m1=%04x m2=%04x r=%04x\n", (unsigned)pairs[i][0], (unsigned)pairs[i][1], (unsigned)r);
    }
    write16(SIO_MODE, mode0); write16(SIO_CTRL, ctrl0);
    ExitCriticalSection();
    printf("\nsio1/sio1-ctrl4: Done.\n");
    for (;;) VSync(0);
    return 0;
}
