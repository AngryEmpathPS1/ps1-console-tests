/*
 * io/io-wq-read1 - A TIMER 0 READ BEHIND N BACK-TO-BACK I/O STORES (the GPU session, 2026-12-02, on main's order; console rule 8:
 * one event and the first few).
 *
 * WHY. hwtests/gpu-tq-pair1's cal rows: nine GP0 stores a cycle apart, then a Timer 0 read - the read came back 536 on eight
 * console runs (four consoles) and 532 on v0.377.393, where the read waits 4 cycles behind the ninth store; a single CHCR store
 * then the read was exact. Whether the 4 cycles are the stores' time on the bus or the read's wait behind them was not known
 * (STATUS "gpu-tq-pair1's cal rows").
 *
 * WHAT IT DOES. The start is locked to Timer 0 (the system clock, reset by hblank; pair1's lock, at count 500), then:
 *   A rows:  jr / nop, the LAST N of nine stores (N = 0 .. 9, entered by a computed jump), the Timer 0 read at once.
 *   B rows:  the same N stores, jr / nop, K nops (K = 0 .. 8), the read - the read 2 + K cycles behind the last store: where its
 *            wait runs out says how long the stores hold the bus.
 * Targets: GP0 with the word 00000000h (a NOP: nothing drawn, the GPU idle), GP0 with the nine words of a 4-bit 32 x 16 textured
 * quad (2Ch; N = 9 only, after GP0(01h): pair1's own row), and Timer 1's target register 1F801118h (sh; an on-die register).
 * Every value is read three times (A) or twice (B: the first is printed, and how many second reads differ).
 * The code from a warm-up call to the read is one section of under 4 KB on a 4 KB boundary (printed; nm on the ELF), the I/O
 * accesses inline; every function is called twice before its first kept read.
 *
 * READ IT LIKE THIS. A row "gp0 nop": 520 is the lock alone (N = 0 reads 522: the jr and its slot). A machine where a store is a
 * cycle and the read never waits reads 522 + N. More than that at N = 1 is the read's own wait behind one store; growth faster
 * than 1 a store is the stores queueing. In a B row the value grows by 1 a K once the wait is gone.
 *
 * THE RULE: run it here first: `node tools/hwrunner.js hwtests/build/io-wq-read1.exe --emu --lock=0 --raw`. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#define T0_COUNT 0x1F801100u
#define T0_MODE  0x1F801104u
#define T1_TARGET 0x1F801118u
#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define I_STAT   0x1F801070u
#define GP0 0x1F801810u
#define GP1 0x1F801814u
#define LOCK_LINE_S "2153"

__asm__(".section .text.timed,\"ax\",@progbits\n.balign 4096\n.globl wq_timed_start\nwq_timed_start:\n.text\n");
extern "C" { extern const char wq_timed_start[]; }
#define TIMED __attribute__((section(".text.timed"), noinline))
#undef read32
#define read32(a) (*(volatile uint32_t*)(a))
#define read16(a) (*(volatile uint16_t*)(a))
#define write32(a, v) (*(volatile uint32_t*)(a) = (v))
#define write16(a, v) (*(volatile uint16_t*)(a) = (v))

static uint32_t clk; static uint16_t lastT;
static TIMED uint32_t now() { const uint16_t t = read16(T2_COUNT); clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static TIMED void waitReady() { const uint32_t t0 = now(); while ((read32(GP1) & 0x14000000u) != 0x14000000u && now() - t0 < 4000000u) {} }
static uint32_t xy(int x, int y) { return ((uint32_t)(y & 0xFFFF) << 16) | (uint32_t)(x & 0xFFFF); }

/* THE LOCK (gpu-tq-pair1's, gpu-rect-mix6's): Timer 0 read once; d = phase - count, a line more if negative; then d cycles to the cycle. */
#define LOCK \
        ".set noreorder\n" \
        "lui $t0, 0x1f80\n" \
        "lhu $t3, 0x1100($t0)\n" \
        "nop\n" \
        "subu $t3, %[phi], $t3\n" \
        "sra $t4, $t3, 31\n" \
        "andi $t4, $t4, " LOCK_LINE_S "\n" \
        "addu $t3, $t3, $t4\n" \
        "andi $t5, $t3, 3\n" \
        "srl $t3, $t3, 2\n" \
        "la $t6, 6f\n" \
        "sll $t5, $t5, 2\n" \
        "subu $t6, $t6, $t5\n" \
        "beqz $t3, 5f\n" \
        "nop\n" \
        "7:\n" \
        "addiu $t3, $t3, -1\n" \
        "nop\n" \
        "bnez $t3, 7b\n" \
        "nop\n" \
        "5:\n" \
        "jr $t6\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "nop\n" \
        "6:\n"
#define ST9(op, off) op " %[w0], " off "($t0)\n" op " %[w1], " off "($t0)\n" op " %[w2], " off "($t0)\n" op " %[w3], " off "($t0)\n" op " %[w4], " off "($t0)\n" \
                     op " %[w5], " off "($t0)\n" op " %[w6], " off "($t0)\n" op " %[w7], " off "($t0)\n" op " %[w8], " off "($t0)\n"
#define NOP8 "nop\n" "nop\n" "nop\n" "nop\n" "nop\n" "nop\n" "nop\n" "nop\n"
/* A: the last n of nine stores, then the read. B: the same, then jr / nop and k nops before the read. */
#define DEFA(name, op, off) \
static TIMED uint32_t name(const uint32_t* w, uint32_t phi, uint32_t n) { \
    uint32_t st; \
    __asm__ volatile( \
        ".set noreorder\n" "la $t1, 1f\n" "sll $t7, %[n], 2\n" "subu $t1, $t1, $t7\n" \
        LOCK "jr $t1\n" "nop\n" ST9(op, off) "1:\n" "lhu %[st], 0x1100($t0)\n" "nop\n" \
        ".set reorder\n" \
        : [st] "=&r"(st) \
        : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [w4] "r"(w[4]), [w5] "r"(w[5]), [w6] "r"(w[6]), [w7] "r"(w[7]), [w8] "r"(w[8]), [n] "r"(n), [phi] "r"(phi) \
        : "t0", "t1", "t3", "t4", "t5", "t6", "t7", "memory"); \
    return st; \
}
#define DEFB(name, op, off) \
static TIMED uint32_t name(const uint32_t* w, uint32_t phi, uint32_t n, uint32_t k) { \
    uint32_t st; \
    __asm__ volatile( \
        ".set noreorder\n" "la $t1, 1f\n" "sll $t7, %[n], 2\n" "subu $t1, $t1, $t7\n" "la $t2, 2f\n" "sll $t7, %[k], 2\n" "subu $t2, $t2, $t7\n" \
        LOCK "jr $t1\n" "nop\n" ST9(op, off) "1:\n" "jr $t2\n" "nop\n" NOP8 "2:\n" "lhu %[st], 0x1100($t0)\n" "nop\n" \
        ".set reorder\n" \
        : [st] "=&r"(st) \
        : [w0] "r"(w[0]), [w1] "r"(w[1]), [w2] "r"(w[2]), [w3] "r"(w[3]), [w4] "r"(w[4]), [w5] "r"(w[5]), [w6] "r"(w[6]), [w7] "r"(w[7]), [w8] "r"(w[8]), [n] "r"(n), [k] "r"(k), [phi] "r"(phi) \
        : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "t7", "memory"); \
    return st; \
}
DEFA(aGp0, "sw", "0x1810") DEFB(bGp0, "sw", "0x1810")
DEFA(aT1,  "sh", "0x1118") DEFB(bT1,  "sh", "0x1118")
static TIMED uint32_t lockRead(uint32_t phi) {
    uint32_t c;
    __asm__ volatile(LOCK "lhu %[c], 0x1100($t0)\n" "nop\n" ".set reorder\n" : [c] "=&r"(c) : [phi] "r"(phi) : "t0", "t3", "t4", "t5", "t6", "memory");
    return c;
}
static TIMED void sync() {
    waitReady();
    write32(I_STAT, ~1u);
    { const uint32_t t0 = now(); while (!(read32(I_STAT) & 1u) && now() - t0 < 2000000u) {} }
    { const uint32_t t0 = now(); while (now() - t0 < 20000u) {} }                  /* in the blanking */
}
/* targets: 0 GP0 NOP words, 1 GP0 the quad's nine words (after GP0(01h)), 2 Timer 1's target */
static uint32_t WN[9], WQ[9], WT[9];
static TIMED uint32_t one(int tg, uint32_t phi, uint32_t n, int k) {
    waitReady();
    if (tg == 1) { write32(GP0, 0x01000000u); waitReady(); }
    sync();
    const uint32_t* w = tg == 0 ? WN : tg == 1 ? WQ : WT;
    const uint32_t v = k < 0 ? (tg == 2 ? aT1(w, phi, n) : aGp0(w, phi, n)) : (tg == 2 ? bT1(w, phi, n, (uint32_t)k) : bGp0(w, phi, n, (uint32_t)k));
    waitReady();
    return v;
}
static uint16_t av[3][10][3], ap[3][2][3], bv[3][4][9], bw[3][4][9], lk[5][3];
static const uint16_t LP[5] = { 0, 500, 1001, 1502, 2003 };      /* 0 first, as in gpu-tq-pair1: the first lock row of a run reads a few cycles off on every machine, and 0 sits on the wrap */
static uint8_t bd[3][4];
static const uint8_t BN[4] = { 1, 2, 4, 9 };
static TIMED void runAll() {
    for (int p = 0; p < 5; p++) { sync(); lockRead(LP[p]); sync(); lockRead(LP[p]); for (int t = 0; t < 3; t++) { sync(); lk[p][t] = (uint16_t)lockRead(LP[p]); } }
    for (int tg = 0; tg < 3; tg++) {
        one(tg, 500, 9, -1); one(tg, 500, 9, -1); one(tg, 500, 9, 8); one(tg, 500, 9, 8);                         /* the code warm: K 8 runs every nop's line (K 0 left one cold: the first cut read +5 at N 1, K 1 .. 6) */
        for (int n = tg == 1 ? 9 : 0; n <= 9; n++) { one(tg, 500, (uint32_t)n, -1); for (int t = 0; t < 3; t++) av[tg][n][t] = (uint16_t)one(tg, 500, (uint32_t)n, -1); }
        for (int p = 0; p < 2; p++) { one(tg, LP[2 + p], 9, -1); for (int t = 0; t < 3; t++) ap[tg][p][t] = (uint16_t)one(tg, LP[2 + p], 9, -1); }
        for (int b = tg == 1 ? 3 : 0; b < 4; b++) {
            one(tg, 500, BN[b], 8); one(tg, 500, BN[b], 8);
            for (int k = 0; k <= 8; k++) { const uint32_t x = one(tg, 500, BN[b], k), y = one(tg, 500, BN[b], k); bv[tg][b][k] = (uint16_t)x; bw[tg][b][k] = (uint16_t)y; if (x != y) bd[tg][b]++; }
        }
    }
}

int main() {
    static const char* const TN[3] = { "gp0 nop", "gp0 quad", "t1 target" };
    printf("\nio/io-wq-read1\n");
    printf("The start locked to Timer 0 at count 500 (the lock alone reads 520), then jr / nop, the last N of nine stores a cycle\n");
    printf("apart and a Timer 0 read: A at once, B behind jr / nop and K more nops. Targets: GP0 with a NOP word, GP0 with a textured\n");
    printf("quad's nine words (after GP0(01h)), Timer 1's target register. No assertions.\n");
    printf("PACK: the timed section starts at %08x (a 4 KB boundary; nm on the ELF: it ends before the next).\n\n", (unsigned)(uint32_t)wq_timed_start);
    for (int i = 0; i < 9; i++) { WN[i] = 0; WT[i] = 0xFFFFu; }
    WQ[0] = 0x2C808080u;
    WQ[1] = xy(192, 128);      WQ[2] = ((480u << 6) << 16);
    WQ[3] = xy(224, 128);      WQ[4] = ((8u | (1u << 4)) << 16) | 32u;
    WQ[5] = xy(192, 144);      WQ[6] = (16u << 8);
    WQ[7] = xy(224, 144);      WQ[8] = (16u << 8) | 32u;
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE), m0 = read16(T0_MODE), t1t = read16(T1_TARGET);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    write32(GP1, 0x04000000u);
    write32(GP1, 0x08000001u);                                                  /* 320 wide, 240 lines, NTSC, 15-bit */
    write32(GP1, 0x05000000u);
    write32(GP1, 0x06000000u | ((0x260u + 320u * 8u) << 12) | 0x260u);
    write32(GP1, 0x07000000u | (256u << 10) | 16u);
    write32(GP1, 0x03000000u);                                                  /* the display on */
    write16(T0_MODE, 0x0003);                                                   /* Timer 0: the system clock, reset by hblank */
    write32(GP0, 0xE1000400u | 8u | (1u << 4));
    write32(GP0, 0xE2000000u);
    write32(GP0, 0xE3000000u);
    write32(GP0, 0xE4000000u | (511u << 10) | 1023u);
    write32(GP0, 0xE5000000u);
    write32(GP0, 0xE6000000u);
    write32(GP0, 0x02204088u); write32(GP0, xy(512, 256)); write32(GP0, xy(128, 256)); waitReady();     /* the 4-bit page: 1111h */
    write32(GP0, 0x02F8F8F8u); write32(GP0, xy(0, 480)); write32(GP0, xy(256, 4)); waitReady();        /* the CLUTs: 7FFFh */
    runAll();
    waitReady();
    write16(T1_TARGET, t1t);
    write16(T0_MODE, m0);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    for (int p = 0; p < 5; p++) printf("lock %4u : %u %u %u\n", (unsigned)LP[p], (unsigned)lk[p][0], (unsigned)lk[p][1], (unsigned)lk[p][2]);
    for (int tg = 0; tg < 3; tg++) {
        for (int n = tg == 1 ? 9 : 0; n <= 9; n++) printf("A %-9s N %d : %u %u %u\n", TN[tg], n, (unsigned)av[tg][n][0], (unsigned)av[tg][n][1], (unsigned)av[tg][n][2]);
        printf("A %-9s N 9 at 1001 : %u %u %u\n", TN[tg], (unsigned)ap[tg][0][0], (unsigned)ap[tg][0][1], (unsigned)ap[tg][0][2]);
        printf("A %-9s N 9 at 1502 : %u %u %u\n", TN[tg], (unsigned)ap[tg][1][0], (unsigned)ap[tg][1][1], (unsigned)ap[tg][1][2]);
    }
    for (int tg = 0; tg < 3; tg++) for (int b = tg == 1 ? 3 : 0; b < 4; b++) {
        printf("B %-9s N %d K 0..8 :", TN[tg], (int)BN[b]);
        for (int k = 0; k <= 8; k++) printf(" %u", (unsigned)bv[tg][b][k]);
        printf(" ; second reads that differ %u\n", (unsigned)bd[tg][b]);
        printf("B %-9s N %d again    :", TN[tg], (int)BN[b]);
        for (int k = 0; k <= 8; k++) printf(" %u", (unsigned)bw[tg][b][k]);
        printf("\n");
    }
    printf("\nio/io-wq-read1: Done.\n");
    for (;;) VSync(0);
}
