/*
 * sio/sio0-port2 - what sio0-port left open (zero-reach, 2026-12-26)
 *
 * WHY. sio0-port, eight runs on four consoles alike: the RX interrupt with CTRL bits 8-9 = 0, 1, 2, 3 came at bytes 1, 1, 2, 4 (psx-spx: 1, 2, 4, 8), and after one byte and one read JOY_STAT.1 was still up: are there two entries for a byte, or
 * another rule? Which byte is lost when nine or more arrive, and when a second is written before the first has left?
 *
 * WHAT IT DOES. The CPU's interrupts stay off. Parts 1 and 4 address nobody or send one address byte; parts 2 and 3 poll the pad in slot 1 the ordinary way (01 42 00 00 00).
 *   1  one byte with nothing selected and RXEN, CTRL written in several ways: how many reads until JOY_STAT.1 falls
 *   2  the pad polled, RX interrupt on, no RXEN: the byte at which JOY_STAT.9 comes, per threshold
 *   3  11 bytes unread, and the last byte of a 3-byte poll read again and again
 *   4  two bytes in a row, one of them the pad's address: an /ACK says which went out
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
static int drain(uint8_t* b, int max) { int n = 0; while (n < max && (read32(JS) & 2)) b[n++] = read8(JD); return n; }
static int until(uint32_t bit, uint32_t len) { uint32_t t = 0; uint16_t l = read16(T2C); while (t < len) { if (read32(I_STAT) & bit) return (int)t; const uint16_t c = read16(T2C); t += (uint16_t)(c - l); l = c; } return -1; }
static void poll(int n) { static const uint8_t P[5] = { 0x01, 0x42, 0, 0, 0 }; write16(JC, 0x1003); wait(600); for (int i = 0; i < n; i++) { write8(JD, P[i]); wait(3000); } }

int main() {
    uint8_t b[24]; int n;
    printf("\nsio/sio0-port2\n");
    printf("JOY_DATA, JOY_STAT, JOY_CTRL and I_STAT.7. No assertions.\n");
    EnterCriticalSection();
    const uint32_t mask = read32(I_MASK); const uint16_t m2 = read16(T2M), jm = read16(JM), jc = read16(JC), jb = read16(JB);
    write32(I_MASK, 0); write16(T2M, 0);

    printf("\n1. entries for one byte, nothing selected\n");
    static const struct { const char* w; uint16_t c, again; int times; } V[7] = { { "CTRL 5            ", 5, 0, 0 }, { "CTRL 805          ", 0x0805, 0, 0 }, { "CTRL 5, then 15   ", 5, 0x15, 1 }, { "CTRL 5, 15 x 4    ", 5, 0x15, 4 }, { "CTRL 5, then 11   ", 5, 0x11, 1 }, { "CTRL 5, then 5    ", 5, 5, 1 }, { "CTRL 805, then 815", 0x0805, 0x0815, 1 } };
    for (int v = 0; v < 7; v++) {
        fresh(V[v].c); write8(JD, 0); wait(2500); const uint16_t c1 = read16(JC); for (int i = 0; i < V[v].times; i++) write16(JC, V[v].again);
        const uint16_t c2 = read16(JC); n = drain(b, 24); printf("   %s CTRL %04x %04x, reads %d", V[v].w, c1, c2, n);
        write8(JD, 0); wait(2500); n = drain(b, 24); printf("; another byte: reads %d, CTRL %04x\n", n, read16(JC));
    }
    for (int k = 0; k < 4; k++) { printf("   bits 8-9 = %d, RXEN before every byte: entries %d..", k, 0); for (int m = 1; m <= 5; m++) { fresh(0x0801 | (k << 8)); for (int i = 0; i < m; i++) { write16(JC, 0x0805 | (k << 8)); write8(JD, 0); wait(2500); } const int f = (read32(JS) >> 9) & 1; n = drain(b, 24); printf(" %d:%d/%d", m, n, f); } printf("\n"); }

    printf("\n2. the threshold with the pad selected (byte : JOY_STAT.9)\n");
    for (int k = 0; k < 4; k++) { fresh(0); write16(JC, 0x0803 | (k << 8)); wait(600); printf("   bits 8-9 = %d:", k); for (int i = 0; i < 10; i++) { static const uint8_t P[5] = { 1, 0x42, 0, 0, 0 }; write8(JD, P[i % 5]); wait(3000); printf(" %d:%u", i + 1, (unsigned)(read32(JS) >> 9) & 1); if (i == 4) { write16(JC, 0x0801 | (k << 8)); wait(600); write16(JC, 0x0803 | (k << 8)); wait(600); } } n = drain(b, 24); printf("  entries %d\n", n); write16(JC, 0); }

    printf("\n3. overflow and the empty read\n");
    static const int L[3][3] = { { 5, 4, 2 }, { 5, 3, 2 }, { 5, 5, 0 } };
    for (int v = 0; v < 3; v++) { fresh(0); for (int k = 0; k < 3; k++) if (L[v][k]) { poll(L[v][k]); write16(JC, 0); wait(600); } n = drain(b, 24); printf("   polls of %d %d %d bytes: %d:", L[v][0], L[v][1], L[v][2], n); for (int i = 0; i < n; i++) printf(" %02x", b[i]); printf("   then %02x %02x\n", read8(JD), read8(JD)); }
    fresh(0); poll(3); write16(JC, 0); n = drain(b, 24); printf("   three bytes: %d, last %02x, then %02x %02x, halfword %04x, word %08x\n", n, b[n ? n - 1 : 0], read8(JD), read8(JD), read16(JD), (unsigned)read32(JD));
    fresh(0); poll(3); write16(JC, 0); { const uint32_t w = read32(JD); printf("   three bytes, a word: %08x, STAT %03x, then %02x\n", (unsigned)w, (unsigned)(read32(JS) & 0x3FF), read8(JD)); }

    printf("\n4. which byte goes out (01h is the pad's address)\n");
    static const struct { const char* w; uint8_t x, y; uint32_t gap; } W[6] = { { "01 then 42 at once", 1, 0x42, 0 }, { "42 then 01 at once", 0x42, 1, 0 }, { "01 then 42 at 60  ", 1, 0x42, 60 }, { "42 then 01 at 60  ", 0x42, 1, 60 }, { "01 then 42 at 300 ", 1, 0x42, 300 }, { "42 then 01 at 300 ", 0x42, 1, 300 } };
    for (int v = 0; v < 6; v++) { fresh(0); write16(JC, 0x1003); wait(600); write8(JD, W[v].x); if (W[v].gap) wait(W[v].gap); write8(JD, W[v].y); const int t = until(SIO, 6000); wait(3000); n = drain(b, 24); printf("   %s: /ACK %s, bytes received %d\n", W[v].w, t < 0 ? "none" : "yes", n); write16(JC, 0); wait(3000); }
    static const uint8_t Q[2][2] = { { 0x42, 0x01 }, { 0x01, 0x42 } };
    for (int v = 0; v < 2; v++) { fresh(1); write8(JD, 0); wait(300); write8(JD, Q[v][0]); wait(150); write8(JD, Q[v][1]); write16(JC, 0x1003); const int t = until(SIO, 6000); wait(3000); printf("   00 under way, waiting %02x then %02x: /ACK %s\n", Q[v][0], Q[v][1], t < 0 ? "none" : "yes"); write16(JC, 0); wait(3000); }

    write16(JC, 0x0040); write16(JC, 0); write16(JM, jm); write16(JB, jb); write16(JC, jc); write16(T2M, m2);
    write32(I_STAT, 0); write32(I_MASK, mask);
    ExitCriticalSection();
    printf("\nsio/sio0-port2: Done.\n");
    for (;;) VSync(0);
}
