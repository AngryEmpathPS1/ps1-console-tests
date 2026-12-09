/*
 * dma/dma-otc-qdepth - how many stores wait behind a DMA6 hold before the CPU stalls, and does a read after them wait for the
 * transfer the last of them started? (2026-12-09, the clock-map session, AngryEmpath's project.)
 * WHY. r3's two smallest big DMA misses on the SCPH-7001 (900012-92 warm 178, this core 251; 900011-3 warm 40, core 80) come back
 * to the console's number when one DPCR store is taken out. In 900012-92 five DMA-register stores land behind one OTC's hold (two
 * DPCR stores, then the next form's MADR, BCR, CHCR); the core holds four (WRITE_BUFFER_DEPTH), stalls the CPU on the fifth until
 * the hold ends, and puts the read after them behind the queue, so it waits for the form the queued CHCR starts. With five places the
 * read goes first and the core reads 179. This counts the places directly (an AI's warm-DMA experiment D, the write buffer while DMA
 * owns RAM), with DMA-register, cached-RAM and uncached-RAM stores as the filler.
 *
 * WHAT IT DOES. Each block built in RAM, run twice after an I-cache flush (rep 0 cold, rep 1 warm; the table A5A5A5A5h before each),
 * DPCR channel 6 on. 16 x D nops, Timer 2 (t0); form A (top word 1023, 48 words); K filler stores of kind F (0: DPCR, its own value;
 * 1: sw to cached RAM; 2: sw to the same word through kseg1); form B (top word 700, 40 words: MADR, BCR, CHCR stores); the read Rd
 * (0 none; 1 lw DMA2 CHCR; 2 lw DMA6 CHCR; 3 lhu cached RAM); lhu Timer 2 (t); CHCR6 polled until Start/Busy clears. Then each
 * form's run length (to and with the end marker; 0 when its top word was not written) and, for Rd 2, CHCR6's busy bit as read.
 *   F f K k Rd r  tc <t cold x16>  tw <t warm x16>  c <A,B cold>  w <A,B warm>  [b <busy cold>,<busy warm>]
 * A value: one number when all 16 pre-delays agree, else all 16 joined by '/'. No assertions.
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_MODE  0x1F801124u
#define DPCR 0x1F8010F0u
#define DICR 0x1F8010F4u
#define PAT 0xA5A5A5A5u
#define CODE ((volatile uint32_t *)0x80030000)
#define ND 16
#define BW 1024
#define TA 1023
#define TB 700
#define LA 48
#define LB 40

extern "C" { void ip_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.global ip_flush\nip_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");

static uint32_t buf[BW] __attribute__((aligned(4096)));
static volatile uint32_t out[4];
static uint16_t tc[ND], tw[ND], lc[2][ND], lw[2][ND], bc[ND], bw[ND];

static uint32_t I(uint32_t op, uint32_t rs, uint32_t rt, uint32_t imm) { return (op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF); }
#define SW(rt, off, rs) I(0x2B, rs, rt, off)
#define LW(rt, off, rs) I(0x23, rs, rt, off)
#define LHU(rt, off, rs) I(0x25, rs, rt, off)
#define LUI(rt, imm) I(0xF, 0, rt, imm)
#define ORI(rt, rs, imm) I(0xD, rs, rt, imm)
#define ADDIU(rt, rs, imm) I(9, rs, rt, imm)
#define BNE(rs, rt, off) I(5, rs, rt, off)
#define AND(rd, rs, rt) (((rs) << 21) | ((rt) << 16) | ((rd) << 11) | 0x24)
enum { AT = 1, V0 = 2, V1 = 3, A0 = 4, A1 = 5, A2 = 6, A3 = 7, T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15, T8 = 24 };

static int n;
static void emit(uint32_t w) { CODE[n++] = w; }
static void li(int r, uint32_t v) { emit(LUI(r, v >> 16)); emit(ORI(r, r, v & 0xFFFF)); }
static void otc(int top, int nb) {   /* the console fuzzer's form: addiu at, s0, off; MADR, BCR, CHCR */
    emit(ADDIU(AT, A2, top * 4)); emit(SW(AT, 0x10E0, T0));
    emit(ADDIU(AT, 0, nb)); emit(SW(AT, 0x10E4, T0));
    emit(LUI(AT, 0x1100)); emit(ORI(AT, AT, 2)); emit(SW(AT, 0x10E8, T0));
}
static void gen(int f, int k, int rd, int d, uint32_t base, uint32_t ob, uint32_t dp) {
    n = 0;
    emit(LUI(T0, 0x1F80));
    li(T3, ob); li(T2, (ob & 0x1FFFFFFFu) | 0xA0000000u); li(A2, base); li(T7, dp);
    emit(LUI(T1, 0x0100));                                           /* Start/Busy */
    emit(ADDIU(T8, 0, 0));
    for (int q = 0; q < 16 * d; q++) emit(0);
    emit(LHU(T5, 0x1120, T0));                                       /* t0 */
    otc(TA, LA);
    for (int q = 0; q < k; q++) emit(f == 0 ? SW(T7, 0x10F0, T0) : f == 1 ? SW(0, 12, T3) : SW(0, 12, T2));
    otc(TB, LB);
    if (rd == 1) emit(LW(T8, 0x10A8, T0));                           /* lw DMA2 CHCR (channels 0-3: read first, dma-otc-rfreg) */
    if (rd == 2) emit(LW(T8, 0x10E8, T0));                           /* lw DMA6 CHCR */
    if (rd == 3) emit(LHU(V1, 0x5C, A2));                            /* lhu cached RAM */
    emit(LHU(T4, 0x1120, T0));                                       /* t */
    const int loop = n;                                              /* poll CHCR6 until Start/Busy clears */
    emit(LW(T6, 0x10E8, T0));
    emit(0);
    emit(AND(AT, T6, T1));
    emit(BNE(AT, 0, (uint32_t)(loop - (n + 1))));
    emit(0);
    emit(SW(T5, 0, T3)); emit(SW(T4, 4, T3)); emit(SW(T8, 8, T3));
    emit(0x03E00008u);                                               /* jr ra */
    emit(0);
}
typedef void (*blk_t)(void);

static void fill() { for (int i = 0; i < BW; i++) buf[i] = PAT; }
static void settle() { for (int i = 0; i < 4000; i++) if (!(read32(0x1F8010E8u) & 0x01000000u)) break; }
static uint16_t lenAt(int top) { if (buf[top] == PAT) return 0; int j = top; while (j > top - 120 && buf[j] != PAT) j--; return (uint16_t)(top - j); }
static void row(const char *k, const uint16_t *v) { printf("  %s", k); for (int d = 0; d < ND; d++) printf(" %u", (unsigned)v[d]); }
static void one(const uint16_t *v) {
    int same = 1; for (int d = 1; d < ND; d++) if (v[d] != v[0]) same = 0;
    if (same) printf("%u", (unsigned)v[0]); else for (int d = 0; d < ND; d++) printf(d ? "/%u" : "%u", (unsigned)v[d]);
}
static void lens(const char *k, uint16_t L[2][ND]) { printf("  %s ", k); one(L[0]); printf(","); one(L[1]); }

int main() {
    printf("\ndma/dma-otc-qdepth\n");
    printf("form A (48 words), K filler stores of kind F (0 DPCR, 1 cached RAM, 2 kseg1 RAM), form B (40), the read Rd (0 none; 1 lw DMA2 CHCR; 2 lw DMA6 CHCR; 3 lhu RAM); Timer 2 (t), CHCR6 polled idle: F f K k Rd r  tc x16  tw x16  c <A,B cold>  w <A,B warm>  [b <busy cold>,<busy warm>]. No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE); write16(T2_MODE, 0);
    const uint32_t dpcr0 = read32(DPCR), dicr0 = read32(DICR); write32(DPCR, dpcr0 | 0x08000000u);
    const uint32_t dp = read32(DPCR);
    const uint32_t B = (((uint32_t)buf) & 0x1FFFFFFFu) | 0x80000000u;
    for (int f = 0; f < 3; f++) for (int k = 0; k <= 4; k++) for (int rd = 0; rd < 4; rd++) {
        for (int d = 0; d < ND; d++) {
            gen(f, k, rd, d, B, (uint32_t)out, dp); ip_flush();
            for (int rep = 0; rep < 2; rep++) {
                fill(); ((blk_t)CODE)(); settle();
                const uint16_t t = (uint16_t)((uint16_t)out[1] - (uint16_t)out[0]);
                const uint16_t b = (out[2] & 0x01000000u) ? 1 : 0;
                if (rep == 0) { tc[d] = t; bc[d] = b; } else { tw[d] = t; bw[d] = b; }
                (rep == 0 ? lc : lw)[0][d] = lenAt(TA); (rep == 0 ? lc : lw)[1][d] = lenAt(TB);
            }
        }
        printf("F %d K %d Rd %d", f, k, rd);
        row("tc", tc); row("tw", tw); lens("c", lc); lens("w", lw);
        if (rd == 2) { printf("  b "); one(bc); printf(","); one(bw); }
        printf("\n");
    }
    write32(DICR, dicr0 & 0x00FFFFFFu); write32(DPCR, dpcr0); write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("\ndma/dma-otc-qdepth: Done.\n");
    for (;;) VSync(0);
}
