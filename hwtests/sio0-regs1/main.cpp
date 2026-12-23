/*
 * sio/sio0-regs1 - the controller port's MODE, CTRL and BAUD registers written and read back, and which JOY_STAT bits an /ACK moves (queue session, 2026-12-22)
 *
 * WHY. Mutation batch 6b: a JOY_MODE that loses bit 8 (the clock's polarity) passes every gate, and the /ACK level shown on JOY_STAT bit 8 instead of bit 7 is seen by one gate only.
 *
 * WHAT IT DOES. Interrupts off. MODE, CTRL and BAUD take a list of values, each read back at once (CTRL without its reset, bit 6; the slot-select bit 1 only by itself); all put back.
 * Then slot 1 is selected and ONE byte sent, 81h, the memory card's address: a card answers with /ACK. JOY_STAT is polled for about 3,000 cycles: the OR and the AND of its bits 3-10.
 * The slot is let go after that byte: no command follows, nothing on the card is read or written. The same for 21h, an address nothing answers.
 *   MODE w r / CTRL w r / BAUD w r      hexadecimal, as written and as read
 *   ACK a= or= and=                     JOY_STAT bits 3-10 over the poll (bit 7 the /ACK level, bit 9 the interrupt request)
 * There are no assertions - compare against your emulator. A memory card in slot 1.
 * THE RULE: `node tools/hwrunner.js sio0-regs1 --emu --lock` first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define JD 0x1F801040u
#define JS 0x1F801044u
#define JM 0x1F801048u
#define JC 0x1F80104Au
#define JB 0x1F80104Eu
static void idle(int n) { for (volatile int i = 0; i < n; i++) { } }
static void ack(uint8_t a, uint32_t *o, uint32_t *n) {
    write16(JC, 0x0040); write16(JC, 0); write16(JM, 0x000D); write16(JB, 0x0088);
    idle(200); write16(JC, 0x1003); idle(300);
    write8(JD, a);
    uint32_t vo = 0, va = 0xFFFFFFFFu;
    for (int i = 0; i < 400; i++) { const uint32_t s = read32(JS); vo |= s; va &= s; }
    (void)read8(JD);
    write16(JC, 0x0010); write16(JC, 0); idle(2000);
    *o = vo & 0x07F8u; *n = va & 0x07F8u;
}
int main() {
    static const uint16_t MW[10] = { 0x0000, 0xFFFF, 0x5678, 0x0100, 0x013F, 0x00C0, 0xFE00, 0x000D, 0x0010, 0x0020 };
    static const uint16_t CW[12] = { 0x0000, 0x0001, 0x0002, 0x0004, 0x0008, 0x0020, 0x0080, 0x0300, 0x0C00, 0x1000, 0x2000, 0xC000 };
    static const uint16_t BW[4] = { 0x0088, 0xFFFF, 0x1234, 0x0001 };
    static uint16_t mr[10], cr[12], br[4]; static uint32_t o[2], n[2];
    printf("\nsio/sio0-regs1\n");
    printf("JOY_MODE, JOY_CTRL and JOY_BAUD as they read back; JOY_STAT bits 3-10 while a card's /ACK comes. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m0 = read16(JM), c0 = read16(JC), b0 = read16(JB);
    write16(JC, 0);
    for (int i = 0; i < 10; i++) { write16(JM, MW[i]); mr[i] = read16(JM); }
    write16(JM, 0x000D);
    for (int i = 0; i < 12; i++) { write16(JC, CW[i]); cr[i] = read16(JC); write16(JC, 0); }
    for (int i = 0; i < 4; i++) { write16(JB, BW[i]); br[i] = read16(JB); }
    ack(0x81, &o[0], &n[0]); ack(0x21, &o[1], &n[1]);
    write16(JC, 0x0040); write16(JM, m0); write16(JB, b0); write16(JC, c0 & ~0x0052);
    write32(0x1F801070u, ~0x80u);                    /* the port's interrupt request, raised by the /ACK: acknowledged */
    ExitCriticalSection();
    for (int i = 0; i < 10; i++) printf("MODE w=%04x r=%04x\n", MW[i], mr[i]);
    for (int i = 0; i < 12; i++) printf("CTRL w=%04x r=%04x\n", CW[i], cr[i]);
    for (int i = 0; i < 4; i++) printf("BAUD w=%04x r=%04x\n", BW[i], br[i]);
    printf("ACK a=81 or=%03x and=%03x\n", (unsigned)o[0], (unsigned)n[0]);
    printf("ACK a=21 or=%03x and=%03x\n", (unsigned)o[1], (unsigned)n[1]);
    printf("\nsio/sio0-regs1: Done.\n");
    for (;;) VSync(0);
}
