/*
 * sio/sio0-port3 - does JOY_CTRL's RXEN (bit 2) receive a byte by itself, with nothing sent? (zero-reach, 2026-12-26)
 *
 * WHY. sio0-port2: with RXEN written before a byte and CTRL bits 8-9 at 1, 2 or 3 the FIFO held two entries for one byte sent, 2,500 cycles (2.3 bytes) later; with bits 8-9 at 0, one. psx-spx: "Force Enable Once".
 *
 * WHAT IT DOES. The CPU's interrupts stay off, nothing is selected. RXEN is written and JOY_DATA is not; a trace t:STAT/i over 13,000 cycles (12 bytes), then CTRL and the entries. The same with TXEN off, and one byte sent beside it.
 * No assertions. THE RULE (hwtests/README.md): run here first.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define I_STAT 0x1F801070u
#define I_MASK 0x1F801074u
#define JD 0x1F801040u
#define JS 0x1F801044u
#define JM 0x1F801048u
#define JC 0x1F80104Au
#define JB 0x1F80104Eu
#define T2C 0x1F801120u
#define T2M 0x1F801124u
#define SIO 0x80u

static void wait(uint32_t n) { const uint16_t a = read16(T2C); uint32_t t = 0; uint16_t l = a; while (t < n) { const uint16_t c = read16(T2C); t += (uint16_t)(c - l); l = c; } }
static void fresh(uint16_t ctrl) { write16(JC, 0x0040); write16(JC, 0); write16(JM, 0x000D); write16(JB, 0x0088); wait(3000); for (int i = 0; i < 12; i++) (void)read8(JD); write16(JC, ctrl); write16(JC, ctrl | 0x10); write32(I_STAT, ~SIO); }
static uint32_t tt[40], ts[40]; static int tn;
static void __attribute__((noinline, aligned(16))) trace(uint32_t len) {
    uint32_t last = ~0u, t = 0; uint16_t l = read16(T2C); tn = 0;
    while (t < len) { const uint32_t s = (read32(JS) & 0x3FF) | ((read32(I_STAT) & SIO) << 8); const uint16_t c = read16(T2C); t += (uint16_t)(c - l); l = c; if (s != last && tn < 40) { tt[tn] = t; ts[tn++] = s; last = s; } }
}
static void show(const char* name) { printf("=> %s ", name); for (int i = 0; i < tn; i++) printf(" %u:%03x/%u", (unsigned)tt[i], (unsigned)(ts[i] & 0x3FF), (unsigned)(ts[i] >> 15) & 1); printf("\n"); }
static int drain(uint8_t* b, int max) { int n = 0; while (n < max && (read32(JS) & 2)) b[n++] = read8(JD); return n; }

int main() {
    uint8_t b[24]; int n;
    printf("\nsio/sio0-port3\n");
    printf("JOY_DATA, JOY_STAT, JOY_CTRL and I_STAT.7. No assertions.\n");
    EnterCriticalSection();
    const uint32_t mask = read32(I_MASK); const uint16_t m2 = read16(T2M), jm = read16(JM), jc = read16(JC), jb = read16(JB);
    write32(I_MASK, 0); write16(T2M, 0);

    printf("\n");
    static const char* const NM[3] = { "TXEN, nothing sent", "no TXEN           ", "TXEN, one byte    " };
    for (int m = 0; m < 3; m++) for (int k = 0; k < 4; k++) {
        const uint16_t c = (uint16_t)((m == 1 ? 0 : 1) | 0x0004 | (k << 8)); fresh(c & 1); write16(JC, c); if (m == 2) write8(JD, 0);
        trace(13000); char nm[48]; sprintf(nm, "%s bits 8-9 = %d", NM[m], k); show(nm); const uint16_t c2 = read16(JC); n = drain(b, 24); printf("   CTRL %04x, entries %d\n", c2, n);
    }
    write16(JC, 0x0040); write16(JC, 0); write16(JM, jm); write16(JB, jb); write16(JC, jc); write16(T2M, m2);
    write32(I_STAT, 0); write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\nsio/sio0-port3: Done.\n");
    for (;;) VSync(0);
}
