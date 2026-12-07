/*
 * dma/dma-otc-rfreg - WHICH DMA register reads come back first inside a DMA6 OTC hold, stores queued behind it? dma-otc-rfirst measured one
 * "other channel" register, DMA0 MADR, and it read first in every row; the r3 scoreboard's shrinks (2026-12-07, the clock-map session,
 * AngryEmpath's project; r3-408 900012-47 / 900010-4 / 900010-40) read DMA0 BCR and DMA4 CHCR behind two or three OTC starts and the 7001 WAITS
 * (DMA0 BCR 153 against read-first 108 and queue-wait 136; DMA4 CHCR 139 against 87 / 140) while a DMA0 MADR read behind three reads first
 * (69 against 74 / 110). This reads every DMA register in turn at the same place.
 *
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on. N OTC starts in the
 * console fuzzer's form, back to back (N 2: 25 then 54 words, S 1 nop between - as dma-otc-rfirst; N 3: 57, 60, 20 words, no nops - as r3
 * 900012-47's chain), G 0 / 4 nops, then R: a lw of DMA register R (0 ... 22: channel R/3's MADR / BCR / CHCR for channels 0-6, then DPCR, DICR),
 * lhu Timer 2 (t), 4 nops, lw CHCR6 (c), lhu Timer 2 (t2). After the block, CHCR6 polled idle.
 *   N n G g R r  t  x  c  t2
 * t / t2 less a Timer 2 read just before the first store; x the value read (not printed for CHCR rows of channels other than 6 - their
 * values are the console's leftovers, as the BCRs and MADRs; printed all the same, compare consoles with them only); c CHCR6. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define PAT 0xA5A5A5A5u
#define CODE ((volatile uint32_t *)0x80030000)

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

#define BW 1024
static uint32_t buf[BW] __attribute__((aligned(4096)));
static const int TOP2[2] = { 0x060, 0x0D0 }, LEN2[2] = { 25, 54 };
static const int TOP3[3] = { 0x050, 0x0A0, 0x0F0 }, LEN3[3] = { 57, 60, 20 };
static volatile uint32_t out[5];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, S0 = 16 };
static const int MREG[3] = { A0, A1, A2 };

static int regOff(int r) { return r < 21 ? 0x1080 + 0x10 * (r / 3) + 4 * (r % 3) : (r == 21 ? 0x10F0 : 0x10F4); }

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void otc(int ma, int nb) {   /* the console fuzzer's form */
    emit(ADDIU(AT, ma, 0)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int N, int g, int r, uint32_t base, uint32_t o) {
    const int *top = N == 2 ? TOP2 : TOP3, *len = N == 2 ? LEN2 : LEN3;
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T3, o >> 16)); emit(ORI(T3, T3, o & 0xFFFF));
    for (int i = 0; i < N; i++) { const uint32_t a = base + 4 * top[i]; emit(LUI(MREG[i], a >> 16)); emit(ORI(MREG[i], MREG[i], a & 0xFFFF)); }
    emit(LHU(T5, 0x1120, T0));
    for (int i = 0; i < N; i++) { otc(MREG[i], len[i]); if (N == 2 && i == 0) emit(0); }
    for (int k = 0; k < g; k++) emit(0);
    emit(LW(S0, regOff(r), T0));                                     /* x */
    emit(LHU(T4, 0x1120, T0));                                       /* t */
    for (int i = 0; i < 4; i++) emit(0);
    emit(LW(T6, 0x10E8, T0));                                        /* c */
    emit(LHU(T7, 0x1120, T0));                                       /* t2 */
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T4, 4, T3)); emit(SW(T6, 8, T3)); emit(SW(T7, 12, T3)); emit(SW(S0, 16, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef void (*blk_t)(void);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static void waitIdle() { for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break; }

int main() {
    printf("\ndma/dma-otc-rfreg\n");
    printf("N OTC starts back to back, G nops, then a read of DMA register R (ch R/3 MADR/BCR/CHCR, 21 DPCR, 22 DICR), Timer 2, CHCR6, Timer 2: N n G g R r  t  x  c  t2. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); const uint32_t dp = dpcr0 | 0x08000000u; write32(DPCR, dp);
    const uint32_t B = ((uint32_t)buf) & 0xFFFFFF;
    for (int N = 2; N <= 3; N++) for (int g = 0; g <= 4; g += 4) for (int r = 0; r <= 22; r++) {
        gen(N, g, r, B, (uint32_t)out); ip_flush();
        for (int rep = 0; rep < 2; rep++) { fill(); ((blk_t)CODE)(); waitIdle(); }
        const uint16_t t0 = (uint16_t)out[0];
        printf("N %d G %d R %2d  %u  %08x  %08x  %u\n", N, g, r, (unsigned)(uint16_t)((uint16_t)out[1] - t0), (unsigned)out[4], (unsigned)out[2], (unsigned)(uint16_t)((uint16_t)out[3] - t0));
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-rfreg: Done.\n");
    for (;;) VSync(0);
}
