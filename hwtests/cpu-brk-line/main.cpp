/*
 * cpu-brk-line: DOES THE EXECUTION BREAKPOINT (COP0 BPC) FIRE ON EVERY WORD OF A CACHE LINE, CACHED OR NOT? (the clock-map session,
 * 2026-12-02, main's ask; experiments/clockmap/gamehook/FINDINGS.md)
 *
 * WHY. The cart's mid-game hook (cartrom/rom.c: BPC = T, BPCM = FFFFFFFFh, DCIC = E1800000h) was armed twice on the 5501-u2 at
 * Ridge Racer's 8002E14Ch, word 3 of its line, and never fired. The cart's shell break at 80030000h, word 0 of a line and its first
 * run, does fire on consoles. The emulator compares every executed PC with BPC, so it can't say whether a console's breakpoint only
 * sees fetches that go to memory. psx-spx's DCIC section doesn't say either.
 *
 * WHAT. Our own debug handler at 80000040h (the 16 bytes there saved and put back after: the cart consoles keep the cart's stub there).
 * It records the EPC and the count, turns DCIC off, and returns. A block of 8 nops on a 16-byte line, then jr ra. For each word w = 0..3
 * of its first line, BPC = that word's address, armed with the cart's own DCIC value, then the block called:
 *   cold      the I-cache flushed (FlushCache), then called at word 0: the line comes from memory, fetched from word 0
 *   cold2     flushed, then called at word 2 (words 2 and 3 only): the line's fill starts at word 2
 *   hot       called once unarmed (the line in the cache), then armed and called again
 *   uncached  called through KSEG1 (A000xxxxh), BPC the KSEG1 address
 * Each case three times. A row: the case, w, how many of the three fired, and the EPC the last one gave (0 if none).
 * Interrupts are off throughout. Nothing else is touched. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

extern "C" {
volatile uint32_t brk_epc, brk_n;
void brk_handler(void);
void brk_block(void);
void am_flush(void);
}
__asm__(".set push\n.set noreorder\n.global am_flush\nam_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");   // BIOS A(44h) FlushCache, as hwtests/at-memctrl4

__asm__(
    ".set push\n.set noreorder\n.set noat\n"
    ".text\n.align 4\n.globl brk_handler\nbrk_handler:\n"
    "  mfc0 $k0, $14\n  lui $k1, %hi(brk_epc)\n  sw $k0, %lo(brk_epc)($k1)\n"
    "  lui $k1, %hi(brk_n)\n  lw $k0, %lo(brk_n)($k1)\n  nop\n  addiu $k0, $k0, 1\n  sw $k0, %lo(brk_n)($k1)\n"
    "  mtc0 $zero, $7\n  nop\n  nop\n"
    "  mfc0 $k0, $14\n  nop\n  jr $k0\n  rfe\n"
    ".align 4\n.globl brk_block\nbrk_block:\n"
    "  nop\n  nop\n  nop\n  nop\n  nop\n  nop\n  nop\n  nop\n  jr $ra\n  nop\n"
    ".set pop\n");

static inline void mtc0_3(uint32_t v) { __asm__ volatile("mtc0 %0, $3\n nop" :: "r"(v)); }
static inline void mtc0_5(uint32_t v) { __asm__ volatile("mtc0 %0, $5\n nop" :: "r"(v)); }
static inline void mtc0_7(uint32_t v) { __asm__ volatile("mtc0 %0, $7\n nop\n nop" :: "r"(v)); }
static inline void mtc0_9(uint32_t v) { __asm__ volatile("mtc0 %0, $9\n nop" :: "r"(v)); }
static inline void mtc0_11(uint32_t v) { __asm__ volatile("mtc0 %0, $11\n nop" :: "r"(v)); }
typedef void (*fn_t)(void);
static void arm(uint32_t t) { mtc0_7(0); mtc0_5(0); mtc0_9(0); mtc0_3(t); mtc0_11(0xFFFFFFFFu); mtc0_7(0xE1800000u); }

int main() {
    printf("\ncpu/cpu-brk-line\n");
    printf("COP0 BPC on each word of a cache line: cold, cold entered at word 2, hot, uncached. Fired of 3, the last EPC.\n\n");
    EnterCriticalSection();
    volatile uint32_t* const v40 = (volatile uint32_t*)0x80000040u;
    uint32_t keep[4];
    for (int i = 0; i < 4; i++) keep[i] = v40[i];
    const uint32_t h = (uint32_t)&brk_handler;
    v40[0] = 0x3C1A0000u | (((h >> 16) + ((h & 0x8000u) ? 1 : 0)) & 0xFFFFu);   /* lui k0, hi */
    v40[1] = 0x275A0000u | (h & 0xFFFFu);                                         /* addiu k0, k0, lo */
    v40[2] = 0x03400008u;                                                         /* jr k0 */
    v40[3] = 0;
    am_flush();
    const uint32_t blk = (uint32_t)&brk_block;
    static const char* const NM[4] = { "cold", "cold2", "hot", "uncached" };
    static uint8_t fired[4][4]; static uint32_t epc[4][4];
    for (int c = 0; c < 4; c++) for (int w = 0; w < 4; w++) {
        if (c == 1 && w < 2) continue;
        for (int k = 0; k < 3; k++) {
            const uint32_t base = c == 3 ? ((blk & 0x1FFFFFFFu) | 0xA0000000u) : blk;
            const fn_t call = (fn_t)(c == 1 ? base + 8 : base);
            if (c == 0 || c == 1) am_flush();
            if (c == 2) { mtc0_7(0); am_flush(); ((fn_t)base)(); }
            brk_epc = 0; brk_n = 0;
            arm(base + 4 * w);
            call();
            mtc0_7(0);
            if (brk_n) { fired[c][w]++; epc[c][w] = brk_epc; }
        }
    }
    mtc0_7(0); mtc0_3(0); mtc0_11(0);
    for (int i = 0; i < 4; i++) v40[i] = keep[i];
    am_flush();
    ExitCriticalSection();
    printf("block at %08x\n", (unsigned)blk);
    for (int c = 0; c < 4; c++) for (int w = 0; w < 4; w++) {
        if (c == 1 && w < 2) continue;
        printf("%-8s w %d   fired %u of 3   epc %08x\n", NM[c], w, (unsigned)fired[c][w], (unsigned)epc[c][w]);
    }
    printf("\ncpu/cpu-brk-line: Done.\n");
    for (;;) VSync(0);
}
