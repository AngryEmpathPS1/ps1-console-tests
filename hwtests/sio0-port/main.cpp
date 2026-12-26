/*
 * sio/sio0-port - the controller port by itself: a waiting transmit byte, the TX / RX interrupts, the receive FIFO, JOY_STAT.9 against I_STAT.7, reads of odd bytes (zero-reach, 2026-12-26)
 *
 * WHY. experiments/readthrough/R.md 6 to 9: the emulator restarts a byte when JOY_DATA is written during one, drops one written with TXEN off, has no TX or RX interrupt (JOY_CTRL bits 8-11), a FIFO without an end, FFh for an
 * empty read, and an interrupt at every /ACK whatever JOY_STAT.9 says. No console log says otherwise or so; irq-line (the same day) saw the RX interrupt on four consoles.
 *
 * WHAT IT DOES. The CPU's interrupts stay off. MODE 000Dh, BAUD 0088h (1,088 cycles a byte). Parts 1 to 4 select NOTHING: no pad or card is addressed. Part 5 and 6 poll the pad in slot 1 the ordinary way (01 42 00 00 00).
 *   a trace   t:STAT/i ... - cycles since the write, JOY_STAT bits 0-9, I_STAT bit 7 - a line's entries are its changes, about 45 cycles apart at the finest
 * No assertions. THE RULE (hwtests/README.md): run here first. Every wait has an end.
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
static void now(const char* name) { printf("   %s STAT %03x I_STAT.7 %u CTRL %04x\n", name, (unsigned)(read32(JS) & 0x3FF), (unsigned)(read32(I_STAT) >> 7) & 1, read16(JC)); }
static int drain(uint8_t* b, int max) { int n = 0; while (n < max && (read32(JS) & 2)) b[n++] = read8(JD); return n; }
static int until(uint32_t bit, uint32_t len) { uint32_t t = 0; uint16_t l = read16(T2C); while (t < len) { if (read32(I_STAT) & bit) return (int)t; const uint16_t c = read16(T2C); t += (uint16_t)(c - l); l = c; } return -1; }
static void poll(int n) { static const uint8_t P[5] = { 0x01, 0x42, 0, 0, 0 }; write16(JC, 0x1003); wait(600); for (int i = 0; i < n; i++) { write8(JD, P[i]); wait(3000); } }

int main() {
    uint8_t b[24]; int n;
    printf("\nsio/sio0-port\n");
    printf("JOY_DATA, JOY_STAT, JOY_CTRL and I_STAT.7. No assertions.\n");
    EnterCriticalSection();
    const uint32_t mask = read32(I_MASK); const uint16_t m2 = read16(T2M), jm = read16(JM), jc = read16(JC), jb = read16(JB);
    write32(I_MASK, 0); write16(T2M, 0);

    printf("\n1. the transmitter, nothing selected\n");
    for (int r = 0; r < 2; r++) {
        fresh(1); write8(JD, 0); trace(4000); show("one byte          ");
        fresh(1); write8(JD, 0); write8(JD, 0); trace(6000); show("two, back to back ");
        fresh(1); write8(JD, 0); write8(JD, 0); write8(JD, 0); trace(6000); show("three             ");
        fresh(1); write8(JD, 0); wait(500); write8(JD, 0); trace(6000); show("a second 500 on   ");
    }
    fresh(0); write8(JD, 0); trace(3000); show("TXEN off          "); write16(JC, 1); trace(4000); show("  then on         ");
    fresh(1); write8(JD, 0); wait(300); write16(JC, 0); trace(4000); show("off 300 into it   ");

    printf("\n2. the TX interrupt (CTRL bit 10)\n");
    fresh(0); write16(JC, 0x0401); trace(600); show("put on, idle      "); now("then                ");
    write32(I_STAT, ~SIO); now("I_STAT acknowledged ");
    write16(JC, 0x0411); now("CTRL.4              "); write32(I_STAT, ~SIO); write16(JC, 0x0411); now("both, I_STAT first  "); write16(JC, 0x0411); write32(I_STAT, ~SIO); now("both, CTRL.4 first  ");
    fresh(0); write16(JC, 0x0401); write8(JD, 0); write16(JC, 0x0411); write32(I_STAT, ~SIO); trace(4000); show("a byte under way  ");

    printf("\n3. the RX interrupt (CTRL bit 11)\n");
    fresh(0x0805); write8(JD, 0); trace(4000); show("one byte, 0805h   "); now("then                ");
    write32(I_STAT, ~SIO); now("I_STAT acknowledged "); write16(JC, 0x0815); now("CTRL.4              "); write32(I_STAT, ~SIO); write16(JC, 0x0815); now("both, I_STAT first  "); write16(JC, 0x0815); write32(I_STAT, ~SIO); now("both, CTRL.4 first  ");
    printf("   read %02x\n", read8(JD)); write16(JC, 0x0815); write32(I_STAT, ~SIO); now("byte read, both     ");
    for (int k = 0; k < 4; k++) { fresh(0x0805 | (k << 8)); int at = 0; for (int i = 1; i <= 10 && !at; i++) { write16(JC, 0x0805 | (k << 8)); write8(JD, 0); wait(2500); if (read32(JS) & 0x200) at = i; } printf("   bits 8-9 = %d: JOY_STAT.9 after byte %d\n", k, at); }

    printf("\n4. RXEN (CTRL bit 2) and the FIFO, nothing selected\n");
    fresh(1); write8(JD, 0); wait(2500); now("CTRL 1, a byte      "); fresh(5); write8(JD, 0); wait(2500); now("CTRL 5, a byte      "); (void)read8(JD); write8(JD, 0); wait(2500); now("another, CTRL as is ");
    fresh(1); printf("   empty reads: %02x %02x, halfword %04x, word %08x\n", read8(JD), read8(JD), read16(JD), (unsigned)read32(JD));

    printf("\n5. the FIFO, the pad in slot 1\n");
    fresh(0); poll(5); write16(JC, 0); n = drain(b, 24); printf("   one poll, then read:   %d:", n); for (int i = 0; i < n; i++) printf(" %02x", b[i]); printf("   empty after it: %02x %02x\n", read8(JD), read8(JD));
    fresh(0); poll(5); { const uint32_t w = read32(JD); n = drain(b, 24); printf("   a word first: %08x, left %d:", (unsigned)w, n); for (int i = 0; i < n; i++) printf(" %02x", b[i]); printf("\n"); }
    fresh(0); poll(5); { const uint16_t w = read16(JD); n = drain(b, 24); printf("   a halfword first: %04x, left %d:", w, n); for (int i = 0; i < n; i++) printf(" %02x", b[i]); printf("\n"); }
    fresh(0); for (int k = 0; k < 3; k++) { poll(5 - k); write16(JC, 0); wait(600); } n = drain(b, 24); printf("   three polls (12 bytes) unread: %d:", n); for (int i = 0; i < n; i++) printf(" %02x", b[i]); printf("\n");

    printf("\n6. JOY_STAT.9 and I_STAT.7 at the pad's /ACK\n");
    fresh(0); write16(JC, 0x1003); wait(600); write8(JD, 0x01); trace(3000); show("byte 1            "); now("then                ");
    write32(I_STAT, ~SIO); write8(JD, 0x42); trace(3000); show("I_STAT cleared, 2 "); write16(JC, 0x1013); write32(I_STAT, ~SIO); write8(JD, 0); trace(3000); show("both cleared, 3   "); write16(JC, 0);
    for (int d = 0; d < 6; d++) { fresh(0); write16(JC, 0x1003); wait(600); write8(JD, 0x01); const int t = until(SIO, 4000); if (d) wait(d * 25); write16(JC, 0x1013); write32(I_STAT, ~SIO); trace(400); printf("   IRQ7 at %d, CTRL.4 + %d", t, d * 25); show(""); write16(JC, 0); wait(3000); }

    printf("\n7. bytes and words of the registers\n");
    fresh(0); write16(JC, 0x1003); wait(600); write8(JD, 0x01); wait(3000);
    printf("   STAT  bytes %02x %02x, halfword %04x, word & 7FFh %03x\n", read8(JS), read8(JS + 1), read16(JS) & 0x7FF, (unsigned)(read32(JS) & 0x7FF));
    printf("   MODE  bytes %02x %02x, word %08x\n", read8(JM), read8(JM + 1), (unsigned)read32(JM)); printf("   CTRL  bytes %02x %02x\n", read8(JC), read8(JC + 1)); printf("   BAUD  bytes %02x %02x, word at 4Ch %08x\n", read8(JB), read8(JB + 1), (unsigned)read32(JB - 2));
    { uint32_t lo = ~0u, hi = 0; for (int i = 0; i < 200; i++) { const uint32_t v = read32(JS) >> 11; if (v < lo) lo = v; if (v > hi) hi = v; } printf("   STAT bits 11 up over 200 reads: %u to %u\n", (unsigned)lo, (unsigned)hi); }

    write16(JC, 0x0040); write16(JC, 0); write16(JM, jm); write16(JB, jb); write16(JC, jc); write16(T2M, m2);
    write32(I_STAT, 0); write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\nsio/sio0-port: Done.\n");
    for (;;) VSync(0);
}
