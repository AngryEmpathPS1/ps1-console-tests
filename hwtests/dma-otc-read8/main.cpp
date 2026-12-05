/*
 * dma/dma-otc-read8 - which of a third OTC's stores the second takes, behind a fresh or a not-fresh second start (2026-12-04, the clock-map session;
 * main's ask through AngryEmpath: chase land_otcrdq's case until it holds every case).
 *
 * WHY. hwtests/dma-otc-read7 (the SCPH-7001, 9001, 5501-u2 byte-identical): OTC 1 (25), nop, OTC 2 (54), OTC 3 (40) in the console fuzzer's store form
 * - OTC 1 takes MADR 2 only, its BCR 2 landing after the take ("fresh") - writes tables 0 / 25 / 54: OTC 2's start takes MADR 3 but not BCR 3, and
 * every read after waits for it. This core takes both (0 / 25 / 40) and lets the reads through. With no nop between OTCs 1 and 2 (r2 900009-23 case
 * 2) the consoles' tables are this core's. Does the fresh BCR 2 make OTC 2's start take its registers sooner, or OTC 3's stores land later?
 * WHAT IT DOES. Warm (each block built in RAM, run twice, the second kept; tables A5A5A5A5h first), COP2 on, DPCR channel 6 on: OTC 1 (MADR 1, 25),
 * A nops (0 not fresh, 1 fresh), OTC 2 (MADR 2, 54), G nops, OTC 3's stores in order V (0 MADR 3 then BCR 3 (40), as the fuzzer; 1 BCR 3 first) and
 * its CHCR, 4 nops, lhu Timer 2. CHCR6 polled idle after.
 *   A a G g V v  t  w1 w2 w3  top3  idleT
 * w the words in each table (a run with MADR 3 and BCR 54 writes 54 into table 3; with MADR 2 and BCR 40, 40 into table 2); top3 table 3's top word.
 * No assertions.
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

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
enum { AT = 1, V0 = 2, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T4 = 12, T5 = 13 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void stM(int r) { emit(ADDIU(AT, r, 0)); emit(SW(AT, 0x10E0, T0)); }
static void stB(int r) { emit(ADDIU(AT, r, 0)); emit(SW(AT, 0x10E4, T0)); }
static void stC() { emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0)); }
static void gen(int a, int g, int v, uint32_t a3) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    emit(LUI(T1, a3 >> 16)); emit(ORI(T1, T1, a3 & 0xFFFF)); emit(ADDIU(T2, 0, 40));
    emit(LHU(T5, 0x1120, T0));
    stM(A0); stB(A1); stC();
    for (int i = 0; i < a; i++) emit(0);
    stM(A2); stB(A3); stC();
    for (int i = 0; i < g; i++) emit(0);
    if (v) { stB(T2); stM(T1); } else { stM(T1); stB(T2); }
    stC();
    for (int i = 0; i < 4; i++) emit(0);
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

static const int GS[] = { 0, 1, 2, 3, 4, 6, 8, 12 };
#define NG ((int)(sizeof(GS) / sizeof(GS[0])))

int main() {
    printf("\ndma/dma-otc-read8\n");
    printf("Which of OTC 3's stores OTC 2 takes: A a G g V v  t  w1 w2 w3  top3  idleT. No assertions.\n\n");
    EnterCriticalSection();
    uint32_t sr; __asm__ volatile("mfc0 %0, $12" : "=r"(sr)); __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr | 0x40000000u));
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR); write32(DPCR, dpcr0 | 0x08000000u);
    pad1[0] = 0; pad2[0] = 0;
    const uint32_t A1 = ((uint32_t)&tab1[TW - 2]) & 0xFFFFFF, A2 = ((uint32_t)&tab2[TW - 2]) & 0xFFFFFF, A3 = ((uint32_t)&tab3[TW - 2]) & 0xFFFFFF;
    for (int a = 0; a < 2; a++) for (int v = 0; v < 2; v++) for (int k = 0; k < NG; k++) {
        gen(a, GS[k], v, A3); ip_flush();
        uint32_t res = 0;
        for (int rep = 0; rep < 2; rep++) { fill(); res = ((blk_t)CODE)(A1, 25, A2, 54); waitIdle((uint16_t)res); }
        printf("A %d G %d V %d  %u  %d %d %d  %06x  %u\n", a, GS[k], v, (unsigned)(uint16_t)((res >> 16) - (uint16_t)res), count(tab1), count(tab2), count(tab3),
               (unsigned)(tab3[TW - 2] & 0xFFFFFF), (unsigned)idleT);
    }
    write32(DPCR, dpcr0); write16(T2_MODE, m2);
    __asm__ volatile("mtc0 %0, $12\n nop\n nop" : : "r"(sr));
    ExitCriticalSection();
    printf("\ndma/dma-otc-read8: Done.\n");
    for (;;) VSync(0);
}
