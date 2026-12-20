/*
 * cdrom/cd-getid1 - GetID's SECOND RESPONSE, BYTE FOR BYTE (2026-12-20, the tooling session; main's ask after mutation batch 4: the mutant
 * cd-getid-disctype - the disc-type byte 20h of a licensed Mode 2 disc dropped to 00h - was killed by the `state` gate alone; no CD gate prints
 * GetID's bytes. hwtests/cd-spinpeek printed them on the SCPH-1001 once: "02 00 20 00 53 43 45 41").
 *
 * WHAT IT DOES. Interrupts off, every wait bounded: Init (07h), wait INT3 then INT2; then GetID (1Ah) twice: its first response (INT3: stat) and
 * its second (INT2 or INT5: the eight bytes). Prints
 *   "GETID <n> INT3 <stat>"   "GETID <n> INT<k> <b0> .. <b7>"   (k = 2 for a disc it knows, 5 for none / an error)   or "GETID <n> timeout".
 * A console with no disc answers INT5 08 40 00 00 00 00 00 00; one with a licensed disc 02 00 20 00 'S' 'C' 'E' x. The region letter follows the
 * DISC (SCEA / SCEE / SCEI), not the console. THE RULE: run it on the core first: `node tools/hwrunner.js cd-getid1 --emu --lock` (no disc: INT5).
 * Flag reads as psx-spx "Unstable IRQ Flag polling": a first 1 or 4 is read again; every wait is bounded.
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
static int waitInt(int ms) {                               /* the INT flag (0 on timeout), read twice when 1 or 4 */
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

int main() {
    printf("\ncdrom/cd-getid1\n");
    printf("Init, then GetID twice: the first response and the second, byte for byte. No assertions.\n\n");
    EnterCriticalSection();
    cdIndex(1); write8(CD_R3, 0x1F);                      /* clear the flags */
    cmd(0x0A);                                            /* Init */
    uint8_t b[16];
    int f = waitInt(500); int n = drainResp(b, 16); ackAll();
    printf("INIT first INT%d (%d bytes)\n", f, n);
    f = waitInt(2000); n = drainResp(b, 16); ackAll();
    printf("INIT second INT%d (%d bytes)\n", f, n);
    for (int r = 1; r <= 2; r++) {
        cdIndex(0); cmd(0x1A);
        f = waitInt(500);
        if (!f) { printf("GETID %d timeout\n", r); continue; }
        n = drainResp(b, 16); ackAll();
        printf("GETID %d INT%d", r, f); for (int i = 0; i < n; i++) printf(" %02X", b[i]); printf("\n");
        f = waitInt(3000);
        if (!f) { printf("GETID %d second timeout\n", r); continue; }
        n = drainResp(b, 16); ackAll();
        printf("GETID %d INT%d", r, f); for (int i = 0; i < n; i++) printf(" %02X", b[i]); printf("\n");
    }
    ExitCriticalSection();
    printf("cdrom/cd-getid1: Done.\n");
    for (;;) VSync(0);
}
