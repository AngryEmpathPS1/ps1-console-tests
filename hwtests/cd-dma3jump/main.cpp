/*
 * cdrom/cd-dma3jump - does a branch or jump between a DMA3's CHCR store and the next read decide whether the read beats the transfer?
 * (2026-12-15, the CD session.) hwtests/cd-dma3start on the SCPH-7001: warm, a Timer 2 read 3 nops after the CHCR store beats a 32-word
 * DMA3 out of the CD FIFO, 4 nops waits for its end. hwtests/cd-dma3long K0 warm: the store, a taken beqz, its slot, a jalr and its slot,
 * then a read - the console waits; an emulator counting that read where cd-dma3start's N3 read sits lets it beat (11620100 K0 warm H 171
 * against 274, the unchopped rows ~10 short). r4 900015-302 warm (a read after the fuzz path's jump back) waits too.
 *
 * Each row: MADR and BCR (32 words) stored, Timer 2 read, CHCR 11000000h stored, then a SEQUENCE and a READ, Timer 2 read (a), CHCR polled
 * until Busy clears and the timer read again (b). Sequences (instructions between the store and the read):
 *   n3   nop nop nop                                   n4   nop nop nop nop
 *   b2   b (taken) + slot                              b3   b + slot, nop
 *   nb3  nop, b + slot                                 nb4  nop nop, b + slot
 *   bf2  b + slot to a target two cache lines on       jr2  jalr + slot (the read the subroutine's first)
 *   jr3  nop, jalr + slot                              lg4  beqz (taken) + slot, jalr + slot - cd-dma3long's own
 * READs: T = Timer 2 lhu (a is the read itself); B = BIOS_DELAY lw then the Timer 2 lhu (cd-dma3long's first read).
 * Each row runs twice back to back: C (its code from RAM) and W (from the cache). Interrupts off, the CD's flags polled, every wait
 * bounded (CLAUDE.md console rule 1). Only Setloc / ReadN / Pause / Setmode / Init go to the drive.
 *
 * READ IT LIKE THIS. `<seq> <T|B> C|W: a/b` - a = cycles from the first timer read to the one after the sequence, b = to Busy seen clear.
 * A read that beats the transfer reads a few cycles; one that waits reads the transfer's end (~800). No assertions - compare against
 * your emulator.
 *
 * THE RULE: run it here first: `node hwtests/run.js cd-dma3jump --disc --ntsc --frames=20000 --quiet=3000` (or `node tools/hwrunner.js cd-dma3jump --emu --disc`).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <timer.h>

static volatile uint8_t *CD0 = (volatile uint8_t *)0x1F801800;
static volatile uint8_t *CD1 = (volatile uint8_t *)0x1F801801;
static volatile uint8_t *CD2 = (volatile uint8_t *)0x1F801802;
static volatile uint8_t *CD3 = (volatile uint8_t *)0x1F801803;
static void idx(uint8_t i) { *CD0 = i & 3; }
static uint8_t irqFlag() { idx(1); return *CD3 & 7; }
static void ackAll() { idx(1); *CD3 = 0x1F; }
static void param(uint8_t v) { idx(0); *CD2 = v; }
static uint8_t bcd(uint8_t v) { return ((v / 10) << 4) | (v % 10); }

static uint32_t clk; static uint16_t lastT;
static inline uint32_t now() { uint16_t t = readTimer(2); clk += (uint16_t)(t - lastT); lastT = t; return clk; }

static uint8_t waitInt(uint32_t limit) {
    const uint32_t t0 = now();
    for (;;) {
        uint8_t f = irqFlag();
        if (f == 1 || f == 4) f = irqFlag();
        if (f) return f;
        if (now() - t0 > limit) return 0;
    }
}
static uint8_t cmd(uint8_t c, const uint8_t *p, int np, uint32_t limit = 3386880) {
    idx(0); for (int i = 0; i < np; i++) param(p[i]);
    idx(0); *CD1 = c;
    const uint8_t f = waitInt(limit);
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    return f;
}
static uint32_t load(uint32_t lba) {
    const uint32_t a = lba + 150; const uint8_t loc[3] = { bcd(a / 4500), bcd((a / 75) % 60), bcd(a % 75) };
    if (cmd(0x02, loc, 3) != 3) return 1;
    if (cmd(0x06, 0, 0) != 3) return 2;
    if (waitInt(135476000u) != 1) return 3;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0); *CD3 = 0x00; *CD3 = 0x80;
    if (cmd(0x09, 0, 0) != 3) return 4;
    if (waitInt(67738000u) != 2) return 5;
    idx(1); for (int i = 0; i < 16 && (*CD0 & 0x20); i++) (void)*CD1;
    ackAll();
    idx(0);
    return (*CD0 & 0x40) ? 0 : 6;
}

static uint32_t buf[64];
#define T2 ((volatile uint16_t *)0x1F801120u)
#define MADR3 ((volatile uint32_t *)0x1F8010B0u)
#define BCR3 ((volatile uint32_t *)0x1F8010B4u)
#define CHCR3 ((volatile uint32_t *)0x1F8010B8u)
struct Row { uint16_t a, b; };

/* the READs: $t1 gets the Timer 2 value after it; $t8 = 1F80h << 16 */
#define RT "lhu $t1, 0x1120($t8)\n"
#define RB "lw $t5, 0x1010($t8)\n lhu $t1, 0x1120($t8)\n"
extern "C" void subT(void); extern "C" void subB(void);
__asm__(".set push\n.set noreorder\n"
        ".balign 16\n.global subT\nsubT:\n " RT " jr $ra\n nop\n"
        ".balign 16\n.global subB\nsubB:\n " RB " jr $ra\n nop\n.set pop\n");

/* the SEQUENCEs, each ending in its READ (R); jalr ones call $t3 (the READ's subroutine) */
#define S_n3(R)  "nop\n nop\n nop\n " R
#define S_n4(R)  "nop\n nop\n nop\n nop\n " R
#define S_b2(R)  "b 1f\n nop\n1: " R
#define S_b3(R)  "b 1f\n nop\n1: nop\n " R
#define S_nb3(R) "nop\n b 1f\n nop\n1: " R
#define S_nb4(R) "nop\n nop\n b 1f\n nop\n1: " R
#define S_bf2(R) "b 1f\n nop\n .rept 8\n nop\n .endr\n1: " R
#define S_jr2(R) "jalr $t3\n nop\n"
#define S_jr3(R) "nop\n jalr $t3\n nop\n"
#define S_lg4(R) "beqz $zero, 1f\n nop\n nop\n nop\n1: jalr $t3\n nop\n"

#define ROWFN(name, SEQ, SUB) \
static __attribute__((noinline, aligned(64))) void name(Row &r) { \
    const uint32_t m = (uint32_t)buf & 0x1FFFFFFF; \
    *MADR3 = m; *BCR3 = 32; \
    uint32_t s, e; \
    __asm__ volatile(".set noreorder\n lui $t8, 0x1F80\n move $t3, %2\n lui $t2, 0x1100\n lhu %0, 0x1120($t8)\n sw $t2, 0x10B8($t8)\n " SEQ \
                     " nop\n move %1, $t1\n .set reorder\n" \
                     : "=&r"(s), "=&r"(e) : "r"(SUB) : "t1", "t2", "t3", "t5", "t8", "ra", "memory"); \
    for (uint32_t n = 0; (*CHCR3 & 0x01000000) && n < 100000; n++) { } \
    const uint16_t f = *T2; \
    r.a = (uint16_t)(e - s); r.b = (uint16_t)(f - s); \
}
#define PAIR(q) ROWFN(q##_T, S_##q(RT), subT) ROWFN(q##_B, S_##q(RB), subB)
PAIR(n3) PAIR(n4) PAIR(b2) PAIR(b3) PAIR(nb3) PAIR(nb4) PAIR(bf2) PAIR(jr2) PAIR(jr3) PAIR(lg4)

typedef void (*RowFn)(Row &);
#define NSEQ 10
static const char *SN[NSEQ] = { "n3", "n4", "b2", "b3", "nb3", "nb4", "bf2", "jr2", "jr3", "lg4" };
static const RowFn FT[NSEQ] = { n3_T, n4_T, b2_T, b3_T, nb3_T, nb4_T, bf2_T, jr2_T, jr3_T, lg4_T };
static const RowFn FB[NSEQ] = { n3_B, n4_B, b2_B, b3_B, nb3_B, nb4_B, bf2_B, jr2_B, jr3_B, lg4_B };
static Row rows[NSEQ][2][2];   /* [seq][T, B][cold, warm] */

int main() {
    printf("\ncdrom/cd-dma3jump\n");
    printf("A 32-word DMA3 out of the CD FIFO; a branch, jump or nops after its CHCR store, then a read (T Timer 2, B BIOS_DELAY).\n");
    printf("Needs a data disc. No assertions - compare against your emulator.\n\n");
    EnterCriticalSection();
    idx(1); *CD2 = 0;
    ackAll();
    const uint16_t prev = initTimer(2, 0);
    lastT = readTimer(2); clk = 0;
    write32(0x1F8010F0, read32(0x1F8010F0) | 0x00008000);
    const uint8_t m80[1] = { 0x80 };
    const uint8_t i3 = cmd(0x0A, 0, 0); const uint8_t i2 = waitInt(135476000u); ackAll();
    const uint8_t sm = cmd(0x0E, m80, 1);
    printf("Init INT%u/INT%u, Setmode INT%u, BIOS_DELAY %08x CD_DELAY %08x COM_DELAY %08x\n", i3, i2, sm, read32(0x1F801010), read32(0x1F801018), read32(0x1F801020));
    uint32_t lba = 300, used = 16, fails = 0;
    for (int q = 0; q < NSEQ; q++)
        for (int v = 0; v < 2; v++)
            for (int w = 0; w < 2; w++) {
                if (used == 16) { uint32_t r = load(lba++); used = 0; if (r) { fails++; printf("load %u failed at step %u\n", lba - 1, r); if (fails > 3) goto out; } }
                (v ? FB : FT)[q](rows[q][v][w]); used++;
            }
out:
    restoreTimer(2, prev);
    ExitCriticalSection();
    for (int q = 0; q < NSEQ; q++)
        for (int v = 0; v < 2; v++)
            printf("%-3s %c: C %u/%u W %u/%u\n", SN[q], v ? 'B' : 'T', rows[q][v][0].a, rows[q][v][0].b, rows[q][v][1].a, rows[q][v][1].b);
    printf("\nDone.\n");
    for (;;) {}
}
