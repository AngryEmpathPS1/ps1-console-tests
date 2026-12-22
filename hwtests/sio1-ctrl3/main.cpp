/*
 * sio1/sio1-ctrl3 - DOES MODE's BAUD FACTOR GATE SIO1 CTRL BIT 7 AT THE WRITE OR AT THE READ? (queue session, 2026-12-21; hwtests/sio1-ctrl2 measured on the SCPH-7001,
 * 7502 and 9001 that bit 7 reads back only with MODE's factor (bits 0-1) non-zero; this changes the factor BETWEEN the write and the read).
 *   C3 a: MODE=0, CTRL=0080h, MODE=1, read CTRL     (stored while the factor was 0: kept, or lost at the write?)
 *   C3 b: MODE=1, CTRL=0080h, MODE=0, read CTRL     (stored with a factor: masked at the read, or kept?)
 *   C3 c: as b, then MODE=1 again, read CTRL        (masked only at the read: the bit returns)
 *   C3 d: MODE=1, CTRL=0080h, MODE=0, CTRL=0000h, MODE=1, read   (a write while the factor is 0 clears the bit?)
 *   C3 e: MODE=1, CTRL=0080h, MODE=0, CTRL=0004h, MODE=1, read   (a write of another value with the factor 0: bit 7 kept?)
 * No assertions. The runner's MODE / CTRL are put back at the end. THE RULE: `node tools/hwrunner.js sio1-ctrl3 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define SIO_MODE 0x1F801058u
#define SIO_CTRL 0x1F80105Au

static uint16_t rd() { return read16(SIO_CTRL); }

int main() {
    printf("\nsio1/sio1-ctrl3\n");
    printf("SIO1 CTRL bit 7: gated by MODE's factor at the write or at the read (no cable)\n\n");
    EnterCriticalSection();
    const uint16_t mode0 = read16(SIO_MODE), ctrl0 = read16(SIO_CTRL);
    uint16_t r;
    write16(SIO_CTRL, 0); write16(SIO_MODE, 0x0000); write16(SIO_CTRL, 0x0080); write16(SIO_MODE, 0x0001); r = rd(); write16(SIO_CTRL, 0);
    printf("C3 a r=%04x\n", (unsigned)r);
    write16(SIO_CTRL, 0); write16(SIO_MODE, 0x0001); write16(SIO_CTRL, 0x0080); write16(SIO_MODE, 0x0000); r = rd(); write16(SIO_MODE, 0x0001); const uint16_t r2 = rd(); write16(SIO_CTRL, 0);
    printf("C3 b r=%04x\nC3 c r=%04x\n", (unsigned)r, (unsigned)r2);
    write16(SIO_CTRL, 0); write16(SIO_MODE, 0x0001); write16(SIO_CTRL, 0x0080); write16(SIO_MODE, 0x0000); write16(SIO_CTRL, 0x0000); write16(SIO_MODE, 0x0001); r = rd(); write16(SIO_CTRL, 0);
    printf("C3 d r=%04x\n", (unsigned)r);
    write16(SIO_CTRL, 0); write16(SIO_MODE, 0x0001); write16(SIO_CTRL, 0x0080); write16(SIO_MODE, 0x0000); write16(SIO_CTRL, 0x0004); write16(SIO_MODE, 0x0001); r = rd(); write16(SIO_CTRL, 0);
    printf("C3 e r=%04x\n", (unsigned)r);
    write16(SIO_MODE, mode0); write16(SIO_CTRL, ctrl0);
    ExitCriticalSection();
    printf("\nsio1/sio1-ctrl3: Done.\n");
    for (;;) VSync(0);
    return 0;
}
