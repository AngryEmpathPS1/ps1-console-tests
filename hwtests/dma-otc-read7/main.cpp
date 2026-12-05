/*
 * dma/dma-otc-read7 - how long a "fresh" second OTC lets I/O reads through, and what ends it (2026-12-04, the clock-map session; main's ask through
 * AngryEmpath: chase r2 900006-98's case 4 / case 7 until land_otcrdq holds every case or splits).
 *
 * WHY. hwtests/dma-otc-read5 / -read6 (four consoles alike): with one instruction between OTC 1 (25) and OTC 2 (54) in the fuzzer's store form, OTC 1
 * takes OTC 2's MADR and OTC 2's BCR lands after the take; a Timer 2 read 0-9 instructions behind OTC 2's start never waits for OTC 2 (52), where with
 * none between (OTC 1 takes both) it waits (141). land_otcrdq v7 models it as: a start the queue's replay makes after such a store holds back no I/O read
 * for its whole hold, until a store queues behind it. That fits r2 900006-98 (warm 68 -> 11), dma-otc-read (t 1223 -> 323) and holds three2 /
 * dma-otc-long / 900009-23 - but dma-otc-read's CHCR6-idle times come out ~13 short where the base core read ~8 long: a start that takes the bus
 * LATER (a window the reads pass in, the channel ending later) fits both. The two part on a read farther behind the start.
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on. Form F:
 *   0  OTC 1 (25), OTC 2 (54)                     - OTC 1 takes both of OTC 2's stores (the control: reads wait)
 *   1  OTC 1, nop, OTC 2                          - OTC 1 takes MADR 2 only (fresh)
 *   2  OTC 1, nop, OTC 2, OTC 3 (40)              - a third start right behind
 *   3  OTC 1, nop, OTC 2, nop, OTC 3
 *   4  OTC 1, nop, OTC 2, a DPCR store (unchanged) - a store queued behind the fresh start
 * then D nops and lhu Timer 2. Each OTC: addiu/sw MADR, addiu/sw BCR, lui/ori/sw CHCR 11000002h, as the console fuzzer. CHCR6 polled idle after.
 *   F f D d  t  w1 w2 w3  idleT
 * t from just before OTC 1's first store to the read; w the words in each table; idleT from the same start to CHCR6 seen idle. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define PAT 0xA5A5A5A5u
#define TW 64
#define CODE ((volatile uint32_t *)0x80030000)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t tab1[TW] __attribute__((aligned(16)));
static uint32_t pad1[256];
static uint32_t tab2[TW] __attribute__((aligned(16)));
static uint32_t pad2[256];
static uint32_t tab3[TW] __attribute__((aligned(16)));

/* MIPS encodings */
static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
enum { AT = 1, V0 = 2, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, RA = 31 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, nb, 0)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
/* f(a0 = MADR 1, a1 = 25, a2 = MADR 2, a3 = 54); MADR 3, 40 and the DPCR value built in */
static void gen(int f, int d, uint32_t a3, uint32_t dpcr) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T1, a3 >> 16)); emit(ORI(T1, T1, a3 & 0xFFFF)); emit(ADDIU(T2, 0, 40));
    emit(LUI(T3, dpcr >> 16)); emit(ORI(T3, T3, dpcr & 0xFFFF));
    emit(LHU(T5, 0x1120, T0));
    otc(A0, A1);
    if (f >= 1) emit(0);
    otc(A2, A3);
    if (f == 3) emit(0);
    if (f == 2 || f == 3) otc(T1, T2);
    if (f == 4) emit(SW(T3, 0x10F0, T0));
    for (int i = 0; i < d; i++) emit(0);
    emit(LHU(T4, 0x1120, T0));
    emit(0);
    emit((T4 << 16) | (T4 << 11) | (16 << 6));                       /* sll t4, t4, 16 */
    emit((T4 << 21) | (T5 << 16) | (V0 << 11) | 0x25);               /* or v0, t4, t5 */
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef uint32_t (*blk_t)(uint32_t, uint32_t, uint32_t, uint32_t);

static void fill() { for (int i = 0; i < TW; i++) { tab1[i] = PAT; tab2[i] = PAT; tab3[i] = PAT; } }
static uint32_t idleT;
static void waitIdle(uint16_t t0) { idleT = 0xFFFF; for (int i = 0; i < 4000; i++) { const uint32_t c = read32(0x1F8010E8u); const uint16_t t = read16(T2_COUNT); if (!(c & 0x01000000u)) { idleT = (uint16_t)(t - t0); break; } } }
static int count(const uint32_t *t) { int k = 0; for (int i = 0; i < TW; i++) if (t[i] != PAT) k++; return k; }

static const int DS[] = { 0, 2, 4, 6, 8, 10, 12, 14, 16, 20, 24, 32, 40, 48, 64 };
#define ND ((int)(sizeof(DS) / sizeof(DS[0])))

int main() {
    printf("\ndma/dma-otc-read7\n");
    printf("A fresh OTC's read window: F f D d  t  w1 w2 w3  idleT. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dpcr = dpcr0 | 0x08000000u; write32(DPCR, dpcr);
    pad1[0] = 0; pad2[0] = 0;
    const uint32_t A1 = ((uint32_t)&tab1[TW - 2]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[TW - 2]) & 0xFFFFFF, A3 = ((uint32_t)&tab3[TW - 2]) & 0xFFFFFF;
    for (int f = 0; f < 5; f++) for (int k = 0; k < ND; k++) {
        gen(f, DS[k], A3, dpcr); ip_flush();
        uint32_t res = 0;
        for (int rep = 0; rep < 2; rep++) { fill(); res = ((blk_t)CODE)(A1, 25, A2, 54); waitIdle((uint16_t)res); }
        printf("F %d D %d  %u  %d %d %d  %u\n", f, DS[k], (unsigned)(uint16_t)((res >> 16) - (uint16_t)res), count(tab1), count(tab2), count(tab3), (unsigned)idleT);
    }
    write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read7: Done.\n");
    for (;;) VSync(0);
}
