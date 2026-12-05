/*
 * dma/dma-otc-read12 - what a DRAM row crossing in OTC 2's table costs, behind a queue four deep and one five deep (2026-12-04, the clock-map session;
 * main's ask through AngryEmpath: build the held-read model on land_otcqt, re-measured with the full-queue path).
 *
 * WHY. dma-otc-read9's row 1 (OTC 1, nop, OTC 2, OTC 3: the queue B2 C2 M3 B3 C3, five deep) and dma-otc-read7's F 2 D 4 run the same instructions;
 * the consoles read the timer behind them 126 and 111 (F 2's other D 111-121), the core 127..137 on both over four refresh phases. What differs is
 * where OTC 2's table sits: read9's (top 12848h, 54 words down) crosses a 1 KB DRAM row, read7's (12738h) does not. The core charges a crossing
 * DMA_ROW_CROSS_W (5) and holds a full queue's replay DMA_OTC_QUEUE_FULL (12); read7's 15 fewer cycles fit a larger crossing cost with a smaller
 * full-queue hold, or a crossing that costs a full queue more. This parts them: OTC 2's table moved across a row, with the queue short and full.
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on. One 1 KB-aligned
 * buffer: OTC 1's table (25) and OTC 3's (40) where they cross no row; OTC 2's (54) with its top X bytes into a row (X < 212: it crosses one).
 * Forms Q: 0 OTC 1, OTC 2 (the queue C2); 1 OTC 1, nop, OTC 2 (B2 C2); 2 OTC 1, OTC 2, OTC 3 (C2 M3 B3 C3, four); 3 OTC 1, nop, OTC 2, OTC 3
 * (B2 C2 M3 B3 C3, five: read9's row 1). Each in the console fuzzer's store form, then 4 nops, lhu Timer 2. CHCR6 polled idle after.
 *   Q q X x  t  w1 w2 w3  idleT
 * t from a Timer 2 read just before OTC 1's first store; w the words written in each table. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define PAT 0xA5A5A5A5u
#define CODE ((volatile uint32_t *)0x80030000)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 768                                   /* 3 KB: rows at byte 0, 400h, 800h of the buffer */
static uint32_t buf[BW] __attribute__((aligned(1024)));
#define T1TOP 0x900                              /* OTC 1: 900h down 96 bytes, inside row 2 */
#define T3TOP 0xB00                              /* OTC 3: B00h down 156 bytes, inside row 2 */

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
enum { AT = 1, V0 = 2, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T4 = 12, T5 = 13 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, nb, 0)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int q, uint32_t a3) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T1, a3 >> 16)); emit(ORI(T1, T1, a3 & 0xFFFF)); emit(ADDIU(T2, 0, 40));
    emit(LHU(T5, 0x1120, T0));
    otc(A0, A1);
    if (q & 1) emit(0);
    otc(A2, A3);
    if (q >= 2) otc(T1, T2);
    for (int i = 0; i < 4; i++) emit(0);
    emit(LHU(T4, 0x1120, T0));
    emit(0);
    emit((T4 << 16) | (T4 << 11) | (16 << 6));                       /* sll t4, t4, 16 */
    emit((T4 << 21) | (T5 << 16) | (V0 << 11) | 0x25);               /* or v0, t4, t5 */
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef uint32_t (*blk_t)(uint32_t, uint32_t, uint32_t, uint32_t);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static uint32_t idleT;
static void waitIdle(uint16_t t0) { idleT = 0xFFFF; for (int i = 0; i < 4000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(T2_COUNT); if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } } }
static int count(int topByte, int words) { int k = 0; for (int i = 0; i < 64; i++) { const int w = (topByte >> 2) - i; if (w >= 0 && buf[w] != PAT) k++; } return k; }

static const int XS[] = { 0x000, 0x040, 0x0C0, 0x0D0, 0x0D4, 0x0E0, 0x100, 0x200 };
#define NX ((int)(sizeof(XS) / sizeof(XS[0])))

int main() {
    printf("\ndma/dma-otc-read12\n");
    printf("OTC 2's table across a DRAM row, the queue short or full: Q q X x  t  w1 w2 w3  idleT. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR); write32(DPCR, dpcr0 | 0x08000000u);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF, A1 = B + T1TOP, A3 = B + T3TOP;
    for (int q = 0; q < 4; q++) for (int x = 0; x < NX; x++) {
        const uint32_t A2 = B + 0x400 + XS[x];
        gen(q, A3); ip_flush();
        uint32_t res = 0;
        for (int rep = 0; rep < 2; rep++) { fill(); res = ((blk_t)CODE)(A1, 25, A2, 54); waitIdle((uint16_t)res); }
        printf("Q %d X %03x  %u  %d %d %d  %u\n", q, XS[x], (unsigned)(uint16_t)((res >> 16) - (uint16_t)res),
               count(T1TOP, 25), count(0x400 + XS[x], 54), q >= 2 ? count(T3TOP, 40) : 0, (unsigned)idleT);
    }
    write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read12: Done.\n");
    for (;;) VSync(0);
}
