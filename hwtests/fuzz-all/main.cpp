/*
 * fuzz/fuzz-all - THE WHOLE-CONSOLE FUZZER'S HOST (2026-11-13). Not a test of its own: tools/fuzzall.js writes a batch of
 * random cases (MIPS code that touches the CPU, GTE, GPU, MDEC, SPU, DMA, timers and IRQs) and appends them to this
 * program's image as a table; this program runs each case cold and warm, timed to the cycle, and prints what it can read
 * back. The same exe runs on the consoles and on the emulator, and tools/fuzzall.js diffs the three.
 *
 * WHY. 2026-11-12/13 the main session ran seven hand-written two-second tests (hwtests/icache-place*) on the second
 * SCPH-5501 and the PSone; the two agreed byte for byte every time and every one found something. This does that with
 * no hands, across the whole console and all of it at once (the plan: memory note "console fuzz", 2026-11-01).
 *
 * EACH CASE. Its state is rebuilt before each of its two runs (wrap.s fz_one): 2 KB of DATA and the scratchpad from a
 * seeded copy, the GTE's 64 registers, HI/LO and the case's 20 GPRs from the seed, the MDEC reset, GP1(01h), the timers,
 * I_STAT/I_MASK, DPCR/DICR as found. Before the cold run C sets the rest: the GPU's drawing environment (draw area
 * (0,256)-(127,319), offset (0,256), texture page (128,256)) and the draw area filled; the SPU's voices released and
 * keyed off, sound RAM 1000h-1FFFh rewritten from the seed; then the I-cache flushed. After both runs the draw area is
 * read back through GPUREAD and sound RAM 0-1FFFh by DMA.
 *
 * THE LINE. "c id tCold tWarm gprC gprW memC memW gteC gteW vram spuData spuCap" - times in cycles (Timer 2, the start
 * aligned on the refresh grid: wrap.s), the rest hashes (FNV-1a of words). The table's verbose flag adds every value
 * (tools/fuzzall.js's shrinker and trail read those).
 *
 * SAFE. No CD access (but THE CD MODE's reads with flags bit 31: below), no memory-control or cache-control writes, no SIO, no Timer 2 writes, interrupts off throughout;
 * the generator keeps every load and store inside DATA, the scratchpad and a list of I/O registers (tools/fuzzall.js).
 */
#include <common.h>
#include <psxapi.h>
#include <io.h>
#include <stdarg.h>
#include "../dbio/dbio.h"   /* db_input: FEED MODE's cases from the PC (below) */

extern "C" {
uint32_t fz_mark = 0;   /* the outside clock (wrap.s fz_timed): the next start mark, A4h before each pair; 0 = no marks */
void fz_pair(void);
extern uint32_t fz_wrap_start[], fz_wrap_end[];
extern char _end[];
void fz_flush(void);
uint32_t fz_getsr(void);
void fz_setsr(uint32_t);
uint32_t fz_probe(volatile uint16_t *t2, uint32_t target, volatile uint32_t *ramWord);
uint32_t fz_iprobe(volatile uint16_t *t2, uint32_t target, uint32_t stub);
}
__asm__(
    ".text\n.set push\n.set noreorder\n"
    ".global fz_flush\nfz_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n"
    ".global fz_getsr\nfz_getsr:\n  mfc0 $v0, $12\n  jr $ra\n  nop\n"
    ".global fz_setsr\nfz_setsr:\n  mtc0 $a0, $12\n  nop\n  jr $ra\n  nop\n"
    /* fz_align / fz_probe: hwtests/runner's runner_align and runner_probe as they are (a spin to within 240 counts, one more read,
     * a slide down 256 cached nops; then one RAM load between two reads of Timer 2, longer by the stall when a DRAM refresh is on
     * the bus). Registers only, no stack: ra kept in t9.
     * THE SPIN IS BOUNDED (2026-11-18): 131,072 polls (~0.9 M cycles, 18 laps of this host's Timer 2), then it gives up and returns -
     * rfmap2 (these probes before the first case and after the last) left the SCPH-5501-u2 silent for 180 s on 2026-11-18 with
     * nobody to reset it; the emulator ran it to its end from both starts (hwrunner, tools/cartrun.js), so what stopped it is not
     * known, and a timer that is not counting is the one way this code could wait for ever. */
    ".global fz_align\nfz_align:\n"
    "  lui $t7, 2\n"
    "1:\n  lhu $t0, 0($a0)\n  addiu $t7, $t7, -1\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  beqz $t7, 3f\n  sltiu $t2, $t1, 240\n  beqz $t2, 1b\n  nop\n"
    "  lhu $t0, 0($a0)\n  nop\n  subu $t1, $a1, $t0\n  andi $t1, $t1, 0xFFFF\n  addiu $t1, $t1, -16\n"
    "  bltz $t1, 3f\n  nop\n"
    /* THE SLIDE STAYS INSIDE ITSELF (2026-11-18): a second read past this host's Timer 2 reset (it resets AT its target 49151, so it
     * never holds 49151) made the distance 49,135 and the jump landed 196 KB below the slide - an instruction bus error at 7FFD24C0h,
     * which the stock kernel turns into DeliverEvent(F0000010h, 1000h) and SystemError, for ever: the cart consoles' silence
     * (experiments/fuzz-all/2026-11-18-steps/stepemu4.js on the cart start: CAUSE 18h, EPC 7FFD24C0h, sp in the kernel's 85C0h). A
     * distance past the slide returns at once. */
    "  sltiu $t2, $t1, 256\n  beqz $t2, 3f\n  nop\n"
    "  la $t3, 2f\n  sll $t1, $t1, 2\n  subu $t3, $t3, $t1\n  jr $t3\n  nop\n"
    "  .rept 256\n  nop\n  .endr\n"
    "2:\n3:\n  jr $ra\n  nop\n"
    ".global fz_probe\nfz_probe:\n"
    "  move $t9, $ra\n  jal fz_align\n  nop\n"
    "  lhu $t4, 0($a0)\n  lw $t5, 0($a2)\n  lhu $t6, 0($a0)\n  nop\n"
    "  subu $v0, $t6, $t4\n  jr $t9\n  andi $v0, $v0, 0xFFFF\n"
    /* fz_iprobe(T2, target, stub): the same with a call to `stub` (jr ra; nop in uncached RAM, KSEG1) between the two reads: two
     * instruction fetches from RAM, as a cold case's code takes them, where fz_probe takes a data load */
    ".global fz_iprobe\nfz_iprobe:\n"
    "  move $t9, $ra\n  jal fz_align\n  nop\n"
    "  lhu $t4, 0($a0)\n  jalr $a2\n  nop\n  lhu $t6, 0($a0)\n  nop\n"
    "  subu $v0, $t6, $t4\n  jr $t9\n  andi $v0, $v0, 0xFFFF\n"
    ".set pop\n");

/* THE REFRESH PHASE OF THIS RUN'S TIMER 2 (2026-11-17, the console fuzzer; main's "align the host itself"): the two cart consoles
 * start every case 19 cycles from where the four Unirom-booted ones do on the DRAM refresh's 256-cycle grid - batch 10801's table on
 * the phase host at P = 19 gives the SCPH-5501-u2's own batch back 57 / 60 cold and warm on the SCPH-7001, P 18 / 20 42-48, P 0 26
 * (experiments/fuzz-all/2026-11-17-cartsplit/phasefit.js) - though the runner locks the refresh: the cart's runner lands elsewhere.
 * So the host finds the refresh itself, the runner's way (probeRefresh): the probe at each of the 256 phases of Timer 2, twice (the
 * first pass fills the I-cache), the longest read the stall, refR0 its first phase. Timer 2 wraps at 49152 here, a multiple of
 * 256, so the phase holds for the whole run; a pair of reads across the wrap reads 16384 long and is taken back. */
static volatile uint32_t probeWord;
static uint32_t iStub[4] __attribute__((aligned(16))) = { 0x03E00008u, 0, 0, 0 };   /* jr ra; nop - called through KSEG1 */
static uint32_t refR0;
static uint8_t tab[256], itab[256];
/* the 256-phase tables both ways: data load (tab) and two uncached instruction fetches (itab); the cart consoles' cases run as if
 * started 19 cycles off the Unirom ones' (P 19 + 256k: 57 / 60) where the data-load probe reads the same refR0 on all six (70) */
static void probeRefresh() {
    for (int pass = 0; pass < 2; pass++)
        for (uint32_t p = 0; p < 256; p++) {
            /* the target never in the block before the reset (48896-49151): 49151 itself is never read, so the spin's last look and the
             * slide's read can fall either side of the wrap - that block's target goes in the next lap's first block */
            uint32_t base = (((uint32_t)*(volatile uint16_t *)0x1F801120u + 600u) % 49152u) & ~0xFFu; if (base >= 48896u) base = 0;
            const uint32_t tgt = base | p;
            uint32_t d = fz_probe((volatile uint16_t *)0x1F801120u, tgt, &probeWord);
            if (d >= 16384u) d -= 16384u;   /* across the wrap: (t6 - t4) & FFFFh = elapsed + 65536 - 49152 (>= 40000 missed them: RFR 70 on all six) */
            if (pass) tab[p] = d > 255 ? 255 : (uint8_t)d;
            uint32_t base2 = (((uint32_t)*(volatile uint16_t *)0x1F801120u + 600u) % 49152u) & ~0xFFu; if (base2 >= 48896u) base2 = 0;
            const uint32_t tg2 = base2 | p;
            uint32_t di = fz_iprobe((volatile uint16_t *)0x1F801120u, tg2, ((uint32_t)iStub & 0x1FFFFFFFu) | 0xA0000000u);
            if (di >= 16384u) di -= 16384u;
            if (pass) itab[p] = di > 255 ? 255 : (uint8_t)di;
        }
    uint32_t best = 0;
    for (uint32_t p = 1; p < 256; p++) if (tab[p] > tab[best]) best = p;
    for (int i = 0; i < 255 && tab[(best + 255) & 255] == tab[best]; i++) best = (best + 255) & 255;   /* the run's first phase */
    refR0 = best;
}

#define R32(a) (*(volatile uint32_t *)(a))
#define R16(a) (*(volatile uint16_t *)(a))

/* THE HOST'S START WALKED (2026-12-08, the cold-io session; hwtests/fuzz-host-walk builds this file with FZ_WALK): Timer 2 as the
 * runner left it (its T2_MODE = 0 write resets it, then it runs free at the system clock) read at four points from main's entry to the
 * anchor - each the cycles since that write, absolute, where the RFR line's refresh reading is mod 256 (the consoles 225, the core 232:
 * STATUS, the ADDED paragraph under v0.377.416's land_brrm entry). Off (no code) in fuzz-all itself. */
#ifdef FZ_WALK
static volatile uint16_t fzWalk[8];
#define FZ_WK(i) (fzWalk[i] = R16(0x1F801120u))
#else
#define FZ_WK(i) ((void)0)
#endif

/* THE DB-25 OUT (2026-11-17; AngryEmpath's exception to the 1F000000h-1F07FFFFh ban, through main: "Allow it"). SCOPE, exactly:
 *   - this HOST code only, never a generated case (tools/fuzzall.js's generator ban is unchanged);
 *   - writes to 1F060008h ONLY (the GameShark's comms-out byte); reads of 1F060000h (the PC's byte) and 1F020010h (STB) for the handshake;
 *   - a console whose cart is a GameShark only (a stock Datel ROM without our cold block passes on its header, cartIsGameShark): the
 *     host REFUSES unless the cart ROM's cold block at 80190000h ("AESNAP01", its
 *     STAGE record's CART_KIND) says 1 (the GameShark build; 2 is the Power Replay, no comms link) and the Pico's STB is up.
 * Every other address in 1F000000h-1F07FFFFh stays banned for this host and its cases alike. The handshake is cartrom/rom.c's
 * comms_put: wait for STB (bounded: 2,000 reads, then the stream is off for the run), take the PC's byte, write ours (the write pulses ACK).
 * Asked for by the table's flags: bit 4 a copy of every printed line out the DB-25 as well; bit 5 the verbose lines (V*, DRW) out the
 * DB-25 ONLY, the SIO1 log keeping the result lines (the runner's 262,144-character log no longer caps a verbose batch). The
 * receiving end: tools/dbcapread.js on the Pico's bridge port (127.0.0.1:3440). Without the flags, or refused, the host prints as before. */
#define COMMS_STB (*(volatile uint8_t *)0x1F020010u)
#define COMMS_IN (*(volatile uint8_t *)0x1F060000u)
#define COMMS_OUT (*(volatile uint8_t *)0x1F060008u)
static int dbOn, dbVonly, dbLines;
static uint32_t dbBytes;
static int cartIsGameShark(void) {   /* the cold block's frame: records tag(1) width(1) count(2) address(4) values, ended by tag FFh */
    const uint8_t *p = (const uint8_t *)0x80190000u;
    static const char M[8] = { 'A', 'E', 'S', 'N', 'A', 'P', '0', '1' };
    /* A STOCK DATEL ROM (2026-11-25, the console fuzzer, for AngryEmpath: the GameShark 2.3 for the SCPH-1000, read-only flash, so it
     * never carries our cold block). With no cold block at all, the cart's own ROM decides: 1F000000h = 1F000108h (bytes 08 01 00 1F)
     * and the half-word at 1F000100h = 0050h, read off the 2.3 in the SCPH-1001-u2 (scratch/idprobe-1001u2) and in every GameShark /
     * Action Replay / Game Buster 2.x dump in Cartridges/By name (the AR CD 1.55 differs: D0 01 00 1F). A cold block that IS there
     * still decides alone - the Power Replay (our ROM, kind 2) is refused as before. EXP1 reads only; STB must still be up (caller). */
    {
        int cold = 1; for (int i = 0; i < 8; i++) if (p[i] != (uint8_t)M[i]) cold = 0;
        if (!cold) return R32(0x1F000000u) == 0x1F000108u && R16(0x1F000100u) == 0x0050u;
    }
    uint32_t o = 8;
    while (o + 8 <= 256) {
        const uint32_t tag = p[o], w = p[o + 1], cnt = p[o + 2] | (p[o + 3] << 8);
        if (tag == 0xFF || !w || w > 4) return 0;
        if (tag == 0x0F && cnt >= 3) { uint32_t v = 0; for (uint32_t b = 0; b < w; b++) v |= (uint32_t)p[o + 8 + 2 * w + b] << (8 * b); return v == 1; }
        o += 8 + w * cnt;
    }
    return 0;
}
static void dbPut(uint32_t b) {
    if (!dbOn) return;
    for (uint32_t n = 0; !(COMMS_STB & 1); n++) if (n > 2000) { dbOn = 0; return; }
    (void)COMMS_IN;
    COMMS_OUT = (uint8_t)b;
    dbBytes++;
}
/* every printed line goes through here: the BIOS's printf (SIO1, the runner) and, when on, the DB-25 */
/* the line buffer at a fixed place, 8010C000h-8010FFFFh (TEXBUF's end to TABLE): in BSS its 8 KB pushed _end past the file's end, so
 * the case table appended after the image lay inside BSS and the start-up's clearing wiped it ("no case table") */
#define hline ((char *)0x8010C000u)
#define HLINE_MAX 8192u
static uint32_t hlen;
static void hflush(void) {
    hline[hlen] = 0;
    const int verbose = hline[0] == 'V' || (hline[0] == 'D' && hline[1] == 'R' && hline[2] == 'W');
    if (!(dbOn && dbVonly && verbose)) printf("%s", hline);
    if (dbLines) for (uint32_t i = 0; i < hlen; i++) dbPut((uint8_t)hline[i]);
    hlen = 0;
}
static void hput(char c) { if (hlen >= HLINE_MAX - 1) hflush(); hline[hlen++] = c; if (c == 10) hflush(); }
/* THE FIXED-COST HOST (hwtests/fuzz-all-fx, 2026-12-18; STATUS "A fixed-cost host"): built from this very file with FZ_FIXED_COST defined.
 * A printed number is then a FIXED WIDTH where the start code asks for one (%5u, %8x), so what the host prints costs the same whatever the
 * number: the default host's `%x` / `%u` print as many digits as the value has, every printed character is the BIOS's printf out SIO1, and a
 * flags word of 0xf9c0 (pinned) against 0x80 (not) is two characters - about 1,100 cycles - which with the `% 49152` that only a pin ran put the
 * case start a whole 1,536-cycle burn later (the refresh phase and the SPU pair kept, the video line, SIO1's baud timer and the rest not:
 * --pin at shift 0 read cold 70 against 69 on lwc2grid5/lg_1.exe). Without the macro this file builds the default host byte for byte as
 * before (every console log of r3, r4, r5 and the grids was recorded on it). */
#ifdef FZ_FIXED_COST
static void hnum(uint32_t v, uint32_t base, int neg, int width = 0) {
#else
static void hnum(uint32_t v, uint32_t base, int neg) {
#endif
    char t[12]; int n = 0;
    if (neg) hput('-');
    do { const uint32_t d = v % base; t[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); v /= base; } while (v);
#ifdef FZ_FIXED_COST
    while (n < width) t[n++] = '0';
#endif
    while (n) hput(t[--n]);
}
#ifdef FZ_FIXED_COST
#define HW_WIDTH , wd
#else
#define HW_WIDTH
#endif
static void hout(const char *f, ...) {   /* the host's formats only: %u %d %x %c %s */
    va_list ap; va_start(ap, f);
    for (; *f; f++) {
        if (*f != '%') { hput(*f); continue; }
#ifdef FZ_FIXED_COST
        int wd = 0; if (f[1] >= '1' && f[1] <= '9') { wd = f[1] - '0'; f++; }   /* %5u, %8x: zero-padded to that many digits */
#endif
        const char k = *++f;
        if (k == 'u') hnum(va_arg(ap, uint32_t), 10, 0 HW_WIDTH);
        else if (k == 'x') hnum(va_arg(ap, uint32_t), 16, 0 HW_WIDTH);
        else if (k == 'd') { const int v = va_arg(ap, int); hnum(v < 0 ? (uint32_t)-v : (uint32_t)v, 10, v < 0); }
        else if (k == 'c') hput((char)va_arg(ap, int));
        else if (k == 's') for (const char *s = va_arg(ap, const char *); *s; s++) hput(*s);
        else if (k == '%') hput('%');
        else if (!k) break;
    }
    va_end(ap);
}
#define GP0 R32(0x1F801810u)
#define GPUREAD R32(0x1F801810u)
#define GP1 R32(0x1F801814u)
#define GPUSTAT R32(0x1F801814u)
#define I_STAT R32(0x1F801070u)
#define I_MASK R32(0x1F801074u)
#define DPCR R32(0x1F8010F0u)
#define DICR R32(0x1F8010F4u)
#define MDEC1 R32(0x1F801824u)
#define SPU(o) R16(0x1F801C00u + (o))
#define T2 R16(0x1F801120u)

#define CODEBUF  0x80100000u
#define DATA     0x80102000u
#define DATAINIT ((uint32_t *)0x80102800u)
#define SCRINIT  ((uint32_t *)0x80103000u)
#define CTX      ((uint32_t *)0x80103400u)
#define OUT0     ((uint32_t *)0x80104000u)
#define OUT1     ((uint32_t *)0x80105000u)
#define SPUBUF   ((uint32_t *)0x80106000u)
#define TEXBUF   ((uint32_t *)0x80108000u)
#define TABLE    ((uint32_t *)0x80110000u)
#define TABLE_MAX ((0x8012F000u - 0x80110000u) / 4)
#define SCRSAVE  ((uint32_t *)0x8012F000u)

static uint32_t rng;
static uint32_t rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
/* a register's starting value: zero, small, a sign edge or anything */
static uint32_t rval() {
    const uint32_t k = rnd() & 15;
    if (k == 0) return 0;
    if (k < 4) return rnd() & 31;
    if (k == 4) return 0x7FFFFFFFu + (rnd() & 3);
    if (k == 5) return 0xFFFFFFFFu - (rnd() & 15);
    if (k == 6) return rnd() & 0xFFFF;
    return rnd();
}
#define FNV0 2166136261u
static inline uint32_t fnv(uint32_t h, uint32_t w) { return (h ^ w) * 16777619u; }
static uint32_t hashw(const uint32_t *p, uint32_t n, uint32_t h = FNV0) { for (uint32_t i = 0; i < n; i++) h = fnv(h, p[i]); return h; }

static void gpuWait(uint32_t bit) { for (int i = 0; i < 400000 && !(GPUSTAT & (1u << bit)); i++) {} }
static void dmaWait(uint32_t ch) { for (int i = 0; i < 2000000 && (R32(0x1F801088u + ch * 16) & 0x01000000u); i++) {} }
/* Timer 2 wraps at 49,152 from main() on (its target, below), so a step across the wrap is t + 49152 - l: as a 16-bit difference it
 * read 16,384 cycles more and ended the wait at once - ~8 % of the 4,000-cycle waits after a sound RAM refill cut short, the write's
 * tail lost, at the same cases on every console (CPU time decides the wrap) but at others in the emulator (the SPU session,
 * 2026-11-13: batch-600's 26 / 53 / 55). A free-running Timer 2 (before main sets the target) wraps at 65,536: counted short here,
 * so a wait is only ever longer. */
static void idle(uint32_t c) { uint32_t s = 0; uint16_t l = T2; while (s < c) { const uint16_t t = T2; s += t >= l ? (uint32_t)(t - l) : (uint32_t)t + 49152u - l; l = t; } }

static uint16_t spucnt;
static void spuMode(int m) {
    spucnt = (uint16_t)((spucnt & ~0x30) | (m << 4));
    SPU(0x1AA) = spucnt;
    for (int i = 0; i < 100000 && (SPU(0x1AE) & 0x3F) != (spucnt & 0x3F); i++) {}
}
/* A sound RAM READ runs at SPU delay 220931E1h (1F801014h), put back after: at the boot value the console's read is unstable -
 * stray FFFFh pairs every 9 blocks on the second 5501, every 2 on the 7502 (the SPU session, 2026-11-13, hwtests/fuzz-spu sets
 * the same; exact on all three consoles with it) - and the night's spuData findings were that, not the emulator. Only around the
 * readback, so the cases themselves still run at the console's own delay. */
static void spuDma(uint32_t spuAddr, uint32_t *ram, uint32_t words, bool toSpu) {
    const uint32_t spuDelay = R32(0x1F801014u);
    if (!toSpu) R32(0x1F801014u) = 0x220931E1u;
    spuMode(0);
    SPU(0x1A6) = (uint16_t)(spuAddr / 8);
    spuMode(toSpu ? 2 : 3);
    R32(0x1F8010C0u) = (uint32_t)ram & 0xFFFFFF;
    R32(0x1F8010C4u) = ((words / 16) << 16) | 16;
    R32(0x1F8010C8u) = toSpu ? 0x01000201u : 0x01000200u;
    dmaWait(4);
    for (int i = 0; i < 100000 && (SPU(0x1AE) & 0x0400); i++) {}
    if (toSpu) idle(4000);                     /* the SPU still writing its FIFO out (hwtests/fuzz-spu waits the same) */
    spuMode(0);
    R32(0x1F801014u) = spuDelay;
}
static void gpuDmaWords(const uint32_t *p, uint32_t words) {
    GP1 = 0x04000002u;
    R32(0x1F8010A0u) = (uint32_t)p & 0xFFFFFF;
    R32(0x1F8010A4u) = ((words / 16) << 16) | 16;
    R32(0x1F8010A8u) = 0x01000201u;
    dmaWait(2);
    GP1 = 0x04000000u;
}

static uint32_t codeOff;
static uint32_t dpcr0, dicr0;

/* per case, before the cold run: the parts the wrapper does not rebuild */
static void setupCase(uint32_t seed) {
    /* the GPU: idle, then the drawing environment, then the draw area filled */
    gpuWait(26); gpuWait(28);
    GP0 = 0xE1000012u;                         /* texture page (128,256), 4-bit, no dither */
    GP0 = 0xE2000000u;
    GP0 = 0xE3000000u | (256u << 10);          /* draw area (0,256) */
    GP0 = 0xE4000000u | (319u << 10) | 127u;   /* to (127,319) */
    GP0 = 0xE5000000u | (256u << 11);          /* offset (0,256) */
    GP0 = 0xE6000000u;
    gpuWait(26);
    GP0 = 0x02000000u | (rnd() & 0xFFFFFF);
    (void)seed;
    GP0 = 256u << 16;
    GP0 = (64u << 16) | 128u;
    gpuWait(26);
    /* the SPU: every voice released at once and keyed off, its registers from the seed, sound RAM 1000h-1FFFh refilled */
    for (uint32_t v = 0; v < 24; v++) SPU(v * 16 + 0xA) = 0x0000;
    /* ENDX holds until a key-on: every voice keyed on at 2000h (zeros since the runner cleared sound RAM, no end flag in
     * reach), so it reads 0 again, then released at once */
    for (uint32_t v = 0; v < 24; v++) { SPU(v * 16 + 0x6) = 0x2000 / 8; SPU(v * 16 + 0x4) = 0x1000; SPU(v * 16 + 0x8) = 0x000F; }
    SPU(0x188) = 0xFFFF; SPU(0x18A) = 0x00FF;
    idle(768u * 4u);
    SPU(0x18C) = 0xFFFF; SPU(0x18E) = 0x00FF;
    idle(768u * 8u);
    SPU(0x18C) = 0; SPU(0x18E) = 0;
    SPU(0x188) = 0; SPU(0x18A) = 0;
    for (uint32_t r = 0x190; r < 0x19C; r += 2) SPU(r) = 0;
    for (uint32_t v = 0; v < 24; v++) {
        SPU(v * 16 + 0x0) = (uint16_t)(rnd() & 0x3FFF);
        SPU(v * 16 + 0x2) = (uint16_t)(rnd() & 0x3FFF);
        SPU(v * 16 + 0x4) = (uint16_t)(rnd() & 0x3FFF);
        SPU(v * 16 + 0x6) = (uint16_t)(0x200 + (rnd() & 0x1FF));
        SPU(v * 16 + 0x8) = (uint16_t)rnd();
        SPU(v * 16 + 0xA) = (uint16_t)rnd();
        SPU(v * 16 + 0xE) = (uint16_t)(0x200 + (rnd() & 0x1FF));
    }
    spucnt = 0xC000; SPU(0x1AA) = spucnt;
    for (uint32_t i = 0; i < 1024; i++) SPUBUF[i] = rnd();
    spuDma(0x1000, SPUBUF, 1024, true);
    MDEC1 = 0x80000000u;
    idle(200000);                              /* the SPU's transfer and the GPU's fill done before the cold run */
}

static bool dumpVram;
/* TIMER 2 AS THE PROBE NEEDS IT, CHECKED FIRST (2026-11-18): the probes after the host's setup (RFR2, RFR3) left BOTH cart consoles
 * silent (the 5501-u2 on rfmap2, the 1001 on rfmap3; the 7001 ran it in 10 s; the probe at the anchor ran on all six), and a Timer 2
 * not counting, or reset at another target, is the one way they could run that long (each align bounded at 131,072 polls). So the
 * T2S line says what Timer 2 is before each later probe - its mode (bits 0-9: reading clears only 11-12), its target and two counts
 * a few cycles apart - and the probe runs only if the target is still 49150 (main's, below) and the count moved. */
static bool t2Check(const char *tag) {
    const uint32_t md = *(volatile uint16_t *)0x1F801124u & 0x3FFu, tg = *(volatile uint16_t *)0x1F801128u;
    const uint32_t c1 = *(volatile uint16_t *)0x1F801120u;
    for (volatile int i = 0; i < 20; i++) {}
    const uint32_t c2 = *(volatile uint16_t *)0x1F801120u;
    const bool ok = tg == 49150u && c1 != c2 && c1 < 49152u && c2 < 49152u;
    hout("T2S %s %x %u %u %u%s\n", tag, md, tg, c1, c2, ok ? "" : " - the probe skipped");
    return ok;
}
static uint32_t vramHash(bool verbose, uint32_t id) {
    gpuWait(26); gpuWait(28);
    GP0 = 0x01000000u;
    GP0 = 0xC0000000u;
    GP0 = 256u << 16;
    GP0 = (64u << 16) | 128u;
    gpuWait(27);
    uint32_t h = FNV0, rows[64];
    for (uint32_t y = 0; y < 64; y++) {
        uint32_t r = FNV0;
        if (dumpVram) hout("VW %u %u", id, y);   /* flags bit 3: every word of the draw area (a VRAM dump, 64 lines) */
        for (uint32_t x = 0; x < 64; x++) { const uint32_t w = GPUREAD; h = fnv(h, w); r = fnv(r, w); if (dumpVram) hout(" %x", w); }
        if (dumpVram) hout("%c", 10);
        rows[y] = r;
    }
    GP0 = 0xC0000000u; GP0 = (256u << 16) | 128u; GP0 = (1u << 16) | 2u;   /* GPUREAD left on a word of the fixed texture region */
    gpuWait(27);
    (void)GPUREAD;
    if (verbose) { hout("VR %u", id); for (int y = 0; y < 64; y++) hout(" %x", rows[y]); hout("\n"); }
    return h;
}

static bool regsOnly;
static void verboseRun(uint32_t id, int run, const uint32_t *o) {
    const bool vgOnly = run < 0;
    if (vgOnly) run = -run - 1;
    static const uint8_t regs[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 20, 21, 22, 23, 24, 25 };
    hout("VG %u %d %u", id, run, o[0]);
    for (uint32_t i = 0; i < sizeof regs; i++) hout(" %x", o[regs[i]]);
    hout(" %x %x %x\n", o[33], o[34], o[99]);
    if (vgOnly && regsOnly) return;   /* flags bit 2: the registers alone, for probes of 350 cases */
    hout("VX %u %d", id, run);
    for (int i = 0; i < 64; i++) hout(" %x", o[35 + i]);
    if (vgOnly) { hout("\n"); return; }   /* lite: registers and the GTE's */
    hout("\nVD %u %d", id, run);
    for (int i = 0; i < 512; i++) if (o[128 + i] != DATAINIT[i]) hout(" %x:%x", i * 4, o[128 + i]);
    hout("\nVS %u %d", id, run);
    for (int i = 0; i < 256; i++) if (o[640 + i] != SCRINIT[i]) hout(" %x:%x", i * 4, o[640 + i]);
    hout("\n");
}

static uint32_t gprHash(const uint32_t *o) {
    static const uint8_t regs[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 20, 21, 22, 23, 24, 25, 33, 34, 99 };
    uint32_t h = FNV0;
    for (uint32_t i = 0; i < sizeof regs; i++) h = fnv(h, o[regs[i]]);
    return h;
}

/* the breadcrumb: RAM survives a RESET (STATUS line 38652), so a console that hangs in a case can say which through Unirom's
 * memory dump - BREAD = the case's id, BREAD+4 = 1 in the timed runs, 2 in the readback, 0 between cases */
#define BREAD ((volatile uint32_t *)0x8012FC00u)
/* THE STEP BREADCRUMB (2026-11-18, main for AngryEmpath): BREAD[2] = the step each case has reached, in RAM on every console, and with
 * flags bit 27 one byte per step OUT THE DB-25 as well (the scope above: a GameShark and the Pico's STB; the Pico timestamps each), so
 * a hang names its last step live, with no RESET and no trust in RAM - the SCPH-1001's record of 2026-11-18 had case 23's last RAM
 * breadcrumb and not case 24's first, with only the loop between, and the RAM at 80100000h had not kept its contents through the reset
 * (experiments/fuzz-all/2026-11-13/SAFE-MODE.md). The bytes: C0h + (id & 3Fh) a case begins; 82h its setup done; 83h the flush done;
 * 84h its two runs done; 85h the verbose readback; 86h the VRAM hash; 87h the sound RAM read; 88h its line printed. In main: 93h
 * the first case next, 9Fh every case done. */
static int dbSteps;
static void step(uint32_t s) { BREAD[2] = s; if (dbSteps) dbPut(s); }
/* THE OUTSIDE CLOCK (flags bit 28; 2026-11-23, the console fuzzer, for AngryEmpath): four marks per case out the DB-25 - A4h / A5h
 * around the cold run, A6h / A7h around the warm one (wrap.s fz_timed) - stamped by the Pico's crystal, and an MK line with the two
 * alignment burns, so tools/fzclock.js has each run's time from outside the console: (end - start) - burn = the case + a constant.
 * The same scope as the DB-25 out: a GameShark and its Pico up (dbOn); everywhere else fz_mark stays 0 and no MK line is printed. */
static int markOn;
/* THE CD MODE (2026-12-03, main from bus-plan's coverage hole: no fuzz case ever ran DMA3; the console fuzzer). With flags bit 31, a case
 * that names a sector (override type 5: tools/fuzzall.js opCd) gets it read before its cold run - Setloc, ReadN, the INT1, Want Data,
 * Pause and its INT2 - so the drive is paused and the sector waits in the data FIFO while the case runs: the drive's timing (which
 * varies run to run) stays out of the timed run, and the case times the FIFO's read path, DMA3, beside everything else. The first
 * such batch line does Init, the lead-out check (GetTD; The X-Files (USA) Disc 1 ends at 57:59, tools/consolerun.js DISC_AT) and
 * Setmode 80h (double speed, 2,048-byte sectors); a wrong disc or none turns the mode off for the batch (the CD line says why). The CD's
 * interrupts are polled with its enable at 0, as hwtests/cd-small-reads, a first 1 or 4 read again (console rule 1), every wait bounded
 * in time. After each case DMA3 is stopped and its registers zeroed and the FIFO reset; at the end the enable goes back as found. Only
 * Init, GetTD, Setmode, Setloc, ReadN and Pause: no raw servo command. Without bit 31 nothing here runs and no CD register is touched. */
static volatile uint8_t *const CDR = (volatile uint8_t *)0x1F801800u;
static int cdOn, cdArmed, cdBegun;           /* armed: flags bit 31; begun: Init and the disc check done, at the first CD case */
static uint8_t cdIe0, cdR[16];
static uint32_t cdRn, cdLoads, cdFails, cdSkipped, cdWaitK, cdLastS;   /* cdWaitK: thousands of cycles spent waiting for the drive (the cost) */
static inline uint8_t bcdOf(uint32_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static inline void cdIdx(uint32_t i) { CDR[0] = (uint8_t)i; }
static inline uint32_t cdFlag() { cdIdx(1); return CDR[3] & 7u; }
static void cdAck() { cdIdx(1); CDR[3] = 0x1F; cdIdx(0); }
/* the next interrupt within cyc cycles: its type (0: none came), its response bytes in cdR, acknowledged */
static uint32_t cdNext(uint32_t cyc) {
    uint32_t s = 0, f = 0; uint16_t l = T2;
    while (s < cyc) {
        if ((f = cdFlag()) != 0) break;
        const uint16_t t = T2; s += t >= l ? (uint32_t)(t - l) : (uint32_t)t + 49152u - l; l = t;
    }
    cdWaitK += s / 1000; cdLastS = s;
    if (!f) return 0;
    if (f == 1 || f == 4) { idle(300); f = cdFlag(); }   /* a two-bit type half set shows 1 before 3, 4 before 5 (psx-spx) */
    cdRn = 0;
    while ((CDR[0] & 0x20) && cdRn < 16) cdR[cdRn++] = CDR[1];
    cdAck();
    return f;
}
/* a command: its first answer, 3 or 5 (0: none in 2 s); a stray INT1 / INT2 before it acknowledged and passed over, at most four */
static uint32_t cdCmd(uint8_t c, const uint8_t *p, uint32_t np) {
    for (uint32_t i = 0; i < 100000 && (CDR[0] & 0x80); i++) {}   /* BUSYSTS: the last command taken */
    cdIdx(0);
    for (uint32_t i = 0; i < np; i++) CDR[2] = p[i];
    CDR[1] = c;
    /* ONE DEADLINE for the command, stray interrupts included (2026-12-04: five waits of 2 s each could add up to 10 s a command) */
    for (uint32_t left = 67738000u, n = 0; n < 5 && left > 1000; n++) { const uint32_t f = cdNext(left); if (f == 3 || f == 5 || f == 0) return f; left = cdLastS < left ? left - cdLastS : 0; }
    return 0;
}
static uint32_t cdWaitFor(uint32_t want, uint32_t cyc) {
    for (uint32_t left = cyc, n = 0; n < 5 && left > 1000; n++) { const uint32_t f = cdNext(left); if (f == want || f == 0 || f == 5) return f; left = cdLastS < left ? left - cdLastS : 0; }
    return 0;
}
static void cdClear() {
    for (int i = 0; i < 200000 && (R32(0x1F8010B8u) & 0x01000000u); i++) {}   /* DMA3 done, or stopped below */
    R32(0x1F8010B8u) = 0; R32(0x1F8010B0u) = 0; R32(0x1F8010B4u) = 0;
    cdIdx(0); CDR[3] = 0x00;                   /* Want Data off: the FIFO reset */
}
static void cdBegin(uint32_t lead) {         /* lead: the disc's lead-out in seconds (override type 6, tools/fuzzall.js CD_DISCS) */
    cdIdx(0); cdIe0 = CDR[3];                  /* 1803h index 0 reads the interrupt enable */
    cdIdx(1); CDR[2] = 0;                      /* polled */
    cdAck(); cdRn = 0; while ((CDR[0] & 0x20) && cdRn < 16) cdR[cdRn++] = CDR[1];
    cdClear();
    const uint32_t i3 = cdCmd(0x0A, 0, 0), i2 = i3 == 3 ? cdWaitFor(2, 338690000u) : 0;   /* Init; its INT2 within 10 s */
    const uint8_t t0[1] = { 0 }; uint32_t td = 0, mm = 0, ss = 0;
    for (int n = 0; n < 6; n++) { td = cdCmd(0x14, t0, 1); if (td == 3 && cdRn >= 3) break; idle(16934400u); }   /* GetTD 0, as discset.h (6 tries, not its 20: the batch's worst case stays under a minute) */
    if (td == 3 && cdRn >= 3) { mm = (cdR[1] >> 4) * 10 + (cdR[1] & 15); ss = (cdR[2] >> 4) * 10 + (cdR[2] & 15); }
    const int disc1 = td == 3 && mm * 60 + ss + 1 >= lead && mm * 60 + ss <= lead + 1;   /* the named disc: within a second (discset.h) */
    const uint8_t m80[1] = { 0x80 };
    const uint32_t sm = disc1 ? cdCmd(0x0E, m80, 1) : 0;
    cdOn = disc1 && sm == 3;
    hout("CD %s: Init INT%u/INT%u, lead-out %u:%u (GetTD INT%u), Setmode INT%u\n", cdOn ? "on" : disc1 ? "off (Setmode)" : "off: not the batch's disc",
         i3, i2, mm, ss, td, sm);
}
/* the case's sector into the data FIFO, the drive paused: 0, or the step that failed */
static uint32_t cdLoad(uint32_t lba) {
    cdIdx(0); CDR[3] = 0x00;
    const uint32_t a = lba + 150;
    const uint8_t loc[3] = { bcdOf(a / 4500), bcdOf((a / 75) % 60), bcdOf(a % 75) };
    if (cdCmd(0x02, loc, 3) != 3) return 1;                       /* Setloc */
    if (cdCmd(0x06, 0, 0) != 3) return 2;                         /* ReadN */
    const uint32_t d = cdWaitFor(1, 135476000u);                  /* the sector (INT1) within 4 s: the first one spins the disc up */
    if (d != 1) return d ? 3 : 4;
    cdIdx(0); CDR[3] = 0x00; CDR[3] = 0x80;                       /* Want Data, after the INT1's acknowledge (cd-small-reads) */
    if (cdCmd(0x09, 0, 0) != 3) return 5;                         /* Pause ... */
    const uint32_t p = cdWaitFor(2, 67738000u);                   /* ... and its INT2 within 2 s */
    if (p != 2) return p ? 6 : 7;
    cdIdx(0);
    return (CDR[0] & 0x40) ? 0 : 8;                               /* DRQSTS: the FIFO holds data */
}

/* flags bit 1 (lite): only the VG lines (time and registers), for probes of a few hundred cases inside the runner's 256 KB log */
static bool lite;
static void runCase(const uint32_t *c, bool verbose) {
    const uint32_t id = c[0], seed = c[1], nCode = c[2], nOver = c[3];
    BREAD[0] = id; BREAD[1] = 1;
    step(0xC0u | (id & 0x3Fu));
    const uint32_t *code = c + 4, *over = c + 4 + nCode;
    rng = seed * 0x9E3779B9u + 0x1234567u; if (!rng) rng = 1;
    for (int i = 0; i < 8; i++) rnd();
    for (int i = 0; i < 512; i++) DATAINIT[i] = rval();
    for (int i = 0; i < 256; i++) SCRINIT[i] = rval();
    for (int r = 0; r < 32; r++) CTX[8 + r] = rval();
    CTX[40] = rval(); CTX[41] = rval();
    for (int i = 0; i < 64; i++) CTX[48 + i] = rval();
    uint32_t cdLba = 0xFFFFFFFFu, cdLead = 57u * 60u + 59u;   /* no type 6: The X-Files (USA) Disc 1, the first CD host's one disc */
    for (uint32_t i = 0; i < nOver; i++) {
        const uint32_t k = over[2 * i], v = over[2 * i + 1], t = k >> 28, n = k & 0xFFFF;
        if (t == 5) cdLba = v;                 /* THE CD MODE: the case's sector */
        else if (t == 6) cdLead = v;           /* ... and its disc's lead-out, in seconds */
        else if (t == 0 && n < 512) DATAINIT[n] = v;
        else if (t == 1 && n < 256) SCRINIT[n] = v;
        else if (t == 2 && n < 32) CTX[8 + n] = v;
        else if (t == 3 && n < 64) CTX[48 + n] = v;
        else if (t == 4 && n < 2) CTX[40 + n] = v;
    }
    volatile uint32_t *dst = (volatile uint32_t *)(CODEBUF + codeOff);
    for (uint32_t i = 0; i < nCode; i++) dst[i] = code[i];
    dst[nCode] = 0x03E00008u;                  /* jr ra */
    dst[nCode + 1] = 0;
    /* The rest of the last line, and one line more, zeroed (2026-11-17). Before, the words past a short case were the previous
     * case's. The line fill and the bus latch read them, so a trail rung or a repro read differently from the same case after
     * another one (busvalue: repro-9001-14 alone reads 0, the trail's rung did not). CODEBUF + codeOff is 16-byte aligned. */
    for (uint32_t i = nCode + 2, e = ((nCode + 2 + 3) & ~3u) + 4; i < e; i++) dst[i] = 0;
    CTX[0] = CODEBUF + codeOff;
    /* THE CD MODE: the sector read before the setup, whose 200,000-cycle wait then follows the drive's Pause. A failed load prints CDF
     * (the case, the sector, the step: 1 Setloc 2 ReadN 3/4 no INT1 5 Pause 6/7 no INT2 8 FIFO empty, the last response's stat).
     * A CD CASE NEVER RUNS WITHOUT ITS SECTOR (2026-12-04, after the first 7001 trial froze the console with no line out, cause not yet
     * known): with the mode off or the load failed the case is skipped - CDS <case> and no c line (tools/modelscore.js counts it
     * missing) - so no DMA3 or FIFO read ever meets a FIFO with no data; two failed loads turn the mode off for the rest of the batch,
     * so the bounded waits cannot add up to minutes. */
    if (cdLba != 0xFFFFFFFFu) {
        uint32_t r = 0xFFu;
        if (cdArmed && !cdBegun) { cdBegun = 1; step(0x8B); cdBegin(cdLead); }   /* Init and the disc check at the first CD case */
        if (cdOn) {
            step(0x89); r = cdLoad(cdLba); cdLoads++; step(0x8A);
            if (r) { cdFails++; hout("CDF %u %u %u %x\n", id, cdLba, r, cdRn ? cdR[0] : 0xFFu); if (cdFails >= 2) { cdOn = 0; cdClear(); hout("CD off: two loads failed\n"); } }
        }
        if (r) { cdSkipped++; cdClear(); hout("CDS %u\n", id); BREAD[1] = 0; return; }
    }
    setupCase(seed);
    step(0x82);
    fz_flush();
    step(0x83);
    fz_setsr((fz_getsr() & ~1u) | 0x40000000u);
    I_MASK = 0;
    fz_mark = markOn ? 0xA4u : 0u;
    fz_pair();
    fz_mark = 0;
    BREAD[1] = 2;
    I_MASK = 0; I_STAT = 0;
    step(0x84);
    /* THE LAST DRAW FINISHES BEFORE GP1(01h) (2026-11-19, GPU timing 2's over3: once each run cleared its area, a polygon still drawing
     * here showed cut - at k = 0, no overrun at all, the 24h transposed-texture triangle stopped at row 18 and the textured quads lost
     * their second triangle). GP1(01h) cuts the primitive in progress, so the VRAM read back could measure how far the GPU had got, not
     * what the case drew. Bounded wait for GPUSTAT bit 26 (ready for a command word: 0 while a primitive draws), 100,000 polls as over3b. */
    for (int i = 0; i < 100000 && !(GPUSTAT & 0x04000000u); i++) {}
    GP1 = 0x01000000u; GP1 = 0x04000000u;
    if (cdLba != 0xFFFFFFFFu && cdOn) cdClear();   /* THE CD MODE: DMA3 stopped and zeroed, the FIFO reset, before the next case */
    if (verbose) { verboseRun(id, 0, OUT0); verboseRun(id, 1, OUT1); }
    else if (lite) { verboseRun(id, -1, OUT0); verboseRun(id, -2, OUT1); }
    step(0x85);
    const uint32_t vh = vramHash(verbose, id);
    step(0x86);
    for (uint32_t i = 0; i < 2048; i++) SPUBUF[i] = 0;
    spuDma(0x0000, SPUBUF, 2048, false);
    step(0x87);
    const uint32_t sc = hashw(SPUBUF, 1024), sd = hashw(SPUBUF + 1024, 1024);
    if (verbose) { hout("VP %u", id); for (int k = 0; k < 32; k++) hout(" %x", hashw(SPUBUF + k * 64, 64)); hout(" %x\n", SPU(0x19C) | (SPU(0x19E) << 16)); }
    hout("c %u %u %u %x %x %x %x %x %x %x %x %x\n", id, OUT0[0], OUT1[0], gprHash(OUT0), gprHash(OUT1),
           hashw(OUT0 + 128, 768), hashw(OUT1 + 128, 768), hashw(OUT0 + 35, 64), hashw(OUT1 + 35, 64), vh, sd, sc);
    if (markOn) hout("MK %u %u %u\n", id, OUT0[1020], OUT1[1020]);   /* the outside clock: the cold and warm alignment burns */
    step(0x88);
    BREAD[1] = 0;
}

int main() {
    /* Timer 2 from here wraps every 49,152 cycles (32 SPU sample pairs of 1,536, 192 refresh periods of 256): wrap.s aligns
     * each run on (T2 - e) mod 1536, so every case starts at the same place on the refresh grid AND the SPU's sample clock,
     * whatever ran before it. Times above 49,151 cycles alias (none in the generator's range). */
    /* the three timers' modes and targets as found, put back at the end: the cases change Timer 0 and 1, this host Timer 2,
     * and the programs that run after a fuzz job on the same console should find them as they were (main, 2026-11-17) */
    /* THE BOOT PATH'S SETUP, AS FOUND (2026-11-17): the two cart consoles (the 1001, the 5501-u2: the runner started from the cart, no
     * Unirom) time apart from the other four as a group - seed 10600-10601's noise, 44 cold times split {1001, 5501-u2} against
     * {101, 7001, 7502, 9001} (experiments/fuzz-all/oddone.js) - so every batch records what its boot left: the delay / size registers
     * 1F801008h-1F801020h, RAM size 1F801060h, cache control FFFE0130h, DPCR, DICR, I_MASK and SR. READ ONLY, before anything here
     * writes them (the hard rules: none of these is ever written by this host but DPCR / DICR, put back as found). */
    FZ_WK(0);
    uint32_t setup[12];
    for (int i = 0; i < 7; i++) setup[i] = R32(0x1F801008u + i * 4);
    FZ_WK(1);
    setup[7] = R32(0x1F801060u); FZ_WK(4); setup[8] = R32(0xFFFE0130u); FZ_WK(5); setup[9] = R32(0x1F8010F0u); FZ_WK(6); setup[10] = R32(0x1F8010F4u); FZ_WK(7);
    setup[11] = R32(0x1F801074u);
    FZ_WK(2);
    const uint32_t sr0 = fz_getsr();
    uint16_t tmode[3], ttgt[3];
    for (int i = 0; i < 3; i++) { tmode[i] = R16(0x1F801104u + i * 16) & 0x03FFu; ttgt[i] = R16(0x1F801108u + i * 16); }
    FZ_WK(3);
    /* TARGET 49150, A PERIOD OF 49,152 CYCLES (2026-11-19): a target T gives a period of T + 2 cycles on hardware (M104), so the 49151
     * this host set until then ran 49,153 - one cycle past 192 x 256, and the refresh / SPU phase at each case crept one cycle a wrap.
     * The CPU session's rfanchor (experiments/fuzz-all/2026-11-19-rfanchor, consoles 305a0367f): with 49150 the SCPH-7001 and the cart
     * SCPH-1001 read the refresh phase 36 at all three probes, three runs alike; with 49151 they parted by 18 before the first case
     * (the cart's longer setup: more wraps) - the cart split. Every "49152" in this host and wrap.s is now the true period. */
    R16(0x1F801128u) = 49150;
    R16(0x1F801124u) = 0x0008;                 /* system clock, reset after reaching the target */
    const uint16_t e = T2;                     /* the anchor: the runner's locked start put us at a fixed refresh phase */
    hout("\nfuzz/fuzz-all\n");
#ifdef FZ_WALK
    hout("WALK %u %u %u %u WALK2 %u %u %u %u\n", fzWalk[0], fzWalk[1], fzWalk[2], fzWalk[3], fzWalk[4], fzWalk[5], fzWalk[6], fzWalk[7]);
#endif
    EnterCriticalSection();
    const uint32_t mask0 = I_MASK;
    I_MASK = 0;
    fz_setsr(fz_getsr() | 0x40000000u);        /* COP2 on */
    /* the table: appended after the image (tools/fuzzall.js), copied out before anything can use that RAM */
    const uint32_t *src = (const uint32_t *)(((uint32_t)_end + 15) & ~15u);
    for (int i = 0; i < 4096 && src[0] != 0x46555A31u; i++) src += 4;   /* it starts where the file's image ended */
    if (src[0] != 0x46555A31u) { hout("no case table at %x\nDone.\n", (uint32_t)src); for (;;) {} }
    const uint32_t tw = src[4] < TABLE_MAX ? src[4] : TABLE_MAX;
    for (uint32_t i = 0; i < tw; i++) TABLE[i] = src[i];
    for (int i = 0; i < 256; i++) SCRSAVE[i] = R32(0x1F800000u + i * 4);
    const uint32_t nCases = TABLE[1], flags = TABLE[2], bseed = TABLE[3];
    codeOff = (((uint32_t)fz_wrap_end - (uint32_t)fz_wrap_start) + 15) & ~15u;
    /* THE START PHASE AS A KNOB (2026-11-15): flags bits 16-26 add 0..1535 cycles to the anchor, so the same case starts that much
     * later on the refresh grid and the SPU's sample pair - one exe per console, each at its own phase, gives a case's phase
     * spread in one pass (tools/fuzzall.js buildExe({ phase })). 0 is the anchor as before: a table without it reads as ever. */
    const uint32_t phase = ((flags >> 16) & 0x7FF) % 1536;
    /* flags bit 7: the refresh probes (the RFR / RFT / RFI lines here, RFR2 before the first case, RFR3 after the last); OFF unless the
     * table asks - one build of them (rfmap2) left the SCPH-5501-u2 silent, cause not found (experiments/fuzz-all/2026-11-13/SAFE-MODE.md),
     * so a batch runs as it did before them. flags bit 6 (needs bit 7): the anchor put on the refresh grid - e moved back until
     * (e - refR0) mod 256 is flags bits 8-15, so every case starts at the same refresh phase whatever runner started this one. The RFR
     * line: refR0, (e - refR0) mod 256 as found, and the anchor used. MEASURED on all six consoles (rfmap, 2026-11-18): the same tables,
     * the data-load stall from phase 80 and the fetch stall 76-87 with e at 7, the cart consoles included - so the carts' 19 cycles are
     * not this grid at the anchor (experiments/fuzz-all/2026-11-17-cartsplit/). */
    const bool refOn = (flags & 0x80) != 0;
    uint32_t eA = e;
    if (refOn) {
        probeRefresh();
        const uint32_t refD = ((uint32_t)e + 256u * 192u - refR0) & 0xFFu;
#ifdef FZ_FIXED_COST
        /* the pin's arithmetic runs whatever the flags say, and the result is taken or not without a branch: the start costs the same pinned at
         * shift 0, pinned anywhere, or not pinned (the `% 49152` as one conditional subtract: e + 49152 - shift is in [48897, 98303]) */
        { uint32_t v = (uint32_t)e + 49152u - ((refD - ((flags >> 8) & 0xFFu)) & 0xFFu);
          v -= 49152u & (0u - (uint32_t)(v >= 49152u));
          const uint32_t m = 0u - (uint32_t)((flags >> 6) & 1u);
          eA = (v & m) | ((uint32_t)e & ~m); }
        hout("RFR %3u %3u %5u\n", refR0, refD, eA);
#else
        if (flags & 0x40) eA = ((uint32_t)e + 49152u - ((refD - ((flags >> 8) & 0xFFu)) & 0xFFu)) % 49152u;
        hout("RFR %u %u %u\n", refR0, refD, eA);
#endif
        hout("RFT"); for (int i = 0; i < 256; i++) hout(" %u", tab[i]); hout("\n");
        hout("RFI"); for (int i = 0; i < 256; i++) hout(" %u", itab[i]); hout("\n");
    }
#ifdef FZ_FIXED_COST
    { uint32_t s = eA + phase; s -= 49152u & (0u - (uint32_t)(s >= 49152u)); CTX[1] = (uint16_t)s; }
#else
    CTX[1] = (uint16_t)((eA + phase) % 49152);
#endif
    dpcr0 = DPCR; dicr0 = DICR;
    /* THE CHANNELS THE CASES READ START AT 0 (2026-11-17): the console runner loads one program behind another with no reset, so
     * DMA0, 1, 4 and 6's MADR / BCR / CHCR held the LAST program's values until a case wrote them - fuzz 10301-8 read DMA6 MADR
     * 1026F4h on the consoles, 10301-29 DMA0 BCR 13h, where the emulator boots each program from reset and read 0. DMA2 the host
     * sets itself below (the texture), before any case. None of the four is running here: nothing is started. */
    static const uint32_t zch[4] = { 0, 1, 4, 6 };
    for (int i = 0; i < 4; i++) { const uint32_t b = 0x1F801080u + zch[i] * 16; R32(b) = 0; R32(b + 4) = 0; R32(b + 8) = 0; }
    /* DPCR AND DICR AS THE UNIROM-BOOTED CONSOLES HAVE THEM, WHATEVER BOOTED THIS ONE (2026-11-17): the SETUP lines of seed 10700 read
     * DPCR 08009899h / DICR 00840000h on the 101, 7001, 7502, 9001 and this emulator, but 076D4321h (the power-on value) / 0 on the two
     * cart consoles (the cart starts the runner with no Unirom and no kernel DMA setup) - so the host's channel enables went in over
     * different channel priorities there, and those two consoles' cold times parted from the other four as a group (seed 10600-10601:
     * 44 noisy cold times split {1001, 5501-u2} / the rest, experiments/fuzz-all/oddone.js). Both are put back as found at the end. */
    DPCR = 0x08009899u | 0x08080888u;          /* channels 0, 1, 2, 4 and 6 on, at the Unirom consoles' priorities */
    CTX[112] = DPCR; CTX[113] = 0x00840000u;
    /* THE DISPLAY AS ONE STATE WHATEVER BOOTED THIS ONE (2026-12-03, main's pick (c); the console fuzzer). The SCPH-7001 scoreboard's
     * r1: case 900000-56 shrank to one GPUSTAT read, and GPUSTAT & 7FFFDFFFh read 40800012h on the 7001 booted through its GameShark
     * (display off, 256 wide: the cart breaks at the shell's entry before any mode is set) against 40040012h on the emulator booted
     * through Unirom (display on, 512 wide). batch-24602's GPUSTAT-reading cases split the same way: the Unirom 9001 / 7001 against
     * the cart consoles and the emulator (experiments/fuzz-all/scoreboard/r1). So the cases start with the display off (GP1(03h) 1: no
     * scan-out, so no display range or area can matter) and GP1(08h) at 256 x 240, no interlace - which also fixes Timer 0's dot clock
     * - keeping only the PAL bit as found (the 7502). The GPU session's variants of 900003-62 parted the same with the display matched
     * this way (scoreboard/r1, try-1796323048435). What was found is printed (DISP) and put back at the end. */
    const uint32_t disp0 = GPUSTAT;
    if (flags & 0x40000000u) {
        /* DISPLAY ON, at one fixed mode (flags bit 30; main, 2026-12-03: games always run with the display on, and scan-out contention
         * is what the GPU's display-window landers model, so about half of each scoreboard round's seeds run this way): 320 x 240,
         * no interlace, the display area at (0, 0), the standard ranges (x 260h-C60h: 320 dots at the /8 clock; y 10h-100h NTSC,
         * 23h-113h PAL), the PAL bit as found. Still independent of the boot path. The area and ranges cannot be read back, so they
         * are not put back at the end; the runner restores the GPU before the next test (hwtests/runner restoreKernel). */
        const uint32_t pal = (disp0 >> 20) & 1u;
        GP1 = 0x05000000u;
        GP1 = 0x06000000u | (0xC60u << 12) | 0x260u;
        GP1 = pal ? (0x07000000u | (0x113u << 10) | 0x23u) : (0x07000000u | (0x100u << 10) | 0x10u);
        GP1 = 0x08000001u | (pal << 3);
        GP1 = 0x03000000u;
    } else {
        GP1 = 0x03000001u;
        GP1 = 0x08000000u | (((disp0 >> 20) & 1u) << 3);
    }
    hout("DISP %x%s\n", disp0, (flags & 0x40000000u) ? " on 320x240" : " off");
    SPU(0x180) = 0; SPU(0x182) = 0;            /* main volume 0: nothing out of the jack */
    SPU(0x184) = 0; SPU(0x186) = 0; SPU(0x1B0) = 0; SPU(0x1B2) = 0; SPU(0x1B4) = 0; SPU(0x1B6) = 0;
    SPU(0x1AC) = 0x0004;
    spucnt = 0xC000; SPU(0x1AA) = spucnt;
    /* the texture region (128,256)-(255,319): from the batch seed, once */
    rng = bseed | 1;
    for (int i = 0; i < 4096; i++) TEXBUF[i] = rnd();
    gpuWait(26); gpuWait(28);
    GP0 = 0x01000000u;
    GP0 = 0xA0000000u; GP0 = (256u << 16) | 128u; GP0 = (64u << 16) | 128u;
    gpuDmaWords(TEXBUF, 4096);
#ifdef FZ_FIXED_COST
    hout("cases %u codeOff %x flags %8x\n", nCases, codeOff, flags);
#else
    hout("cases %u codeOff %x flags %x\n", nCases, codeOff, flags);
#endif
    hout("SETUP");   /* 1008 100C 1010 1014 1018 101C 1020, 1060, FFFE0130, DPCR, DICR, I_MASK, SR - as the boot path left them */
    for (int i = 0; i < 12; i++) hout(" %x", setup[i]);
    hout(" %x\n", sr0);
    /* the DB-25 out, when the table asks for it (flags bits 4-5; the scope above): refused unless the cart is a GameShark and the Pico's
     * STB is up (200 reads, as rom.c's comms_present). The line says which, so every log records whether its DB-25 copy exists. */
    if (flags & 0x38000030u) {
        const int gs = cartIsGameShark();
        int stb = 0; if (gs) for (uint32_t n = 0; n < 200 && !stb; n++) stb = COMMS_STB & 1;
        dbOn = gs && stb; dbVonly = (flags & 0x20) != 0; dbLines = (flags & 0x30) != 0; dbSteps = (flags & 0x08000000u) != 0;
        markOn = dbOn && (flags & 0x10000000u) != 0;
        hout("DB25 %s%s\n", dbOn ? (dbLines ? (dbVonly ? "on verbose-only" : "on copy") : "on") : gs ? "off: no STB (no Pico)" : "refused: not a GameShark", dbOn && dbSteps ? ", step bytes" : "");
    }
    /* THIS BOOT'S DRAWS (2026-11-17, main for AngryEmpath): on a cart console (the SCPH-1001's GameShark, the SCPH-5501-u2's Power
     * Replay, cart ROM v4) the boot left its per-boot draws at 80190100h - the refresh phase, the SPU's sample clock and key-on class,
     * phi (cartrom/README.md "The draws"; tools/cartdraws.js --raw decodes them). The 1,024 bytes as 256 words on one line, so every
     * batch carries the draws of the boot it ran in (tools/fuzzloop.js keeps them per cart console); elsewhere the words are whatever
     * that RAM holds and nothing reads them. */
    hout("DRW");
    for (int i = 0; i < 256; i++) hout(" %x", R32(0x80190100u + i * 4));
    hout("\n");
    cdArmed = (flags & 0x80000000u) != 0;      /* THE CD MODE (above): Init, the disc check and Setmode come at the first CD case */
    step(0x93);
    uint32_t at = 5;
    /* the refresh again, after the setup and just before the first case, and once more after the last (the cart consoles' cases run
     * as if started 19 cycles off where the probe at the anchor reads the same grid on all six: did something in between move it?) */
    if (refOn && t2Check("RFR2")) { probeRefresh(); hout("RFR2 %u %u\n", refR0, ((uint32_t)e + 49152u - refR0) & 0xFFu); }
    for (uint32_t n = 0; n < nCases && at < tw; n++) {
        const uint32_t *c = TABLE + at;
        lite = (flags & 6) != 0;
        regsOnly = (flags & 4) != 0;
        dumpVram = (flags & 8) != 0;
        runCase(c, flags & 1);
        at += 4 + c[2] + 2 * c[3];
    }
    /* FEED MODE (flags bit 29; 2026-11-24, the console fuzzer, for AngryEmpath: "milk the shit for all it's worth"): after the table,
     * more cases FROM THE PC over a GameShark's DB-25 (hwtests/dbio/dbio.h db_input, the Pico's queue; tools/fzfeed.js fills it), each
     * run exactly as a table case and printed as one (its c line out SIO1 and the DB-25 copy). One loaded program then runs any number
     * of variants - a knife edge searched case by case, no reload between. Per case: 'FEED', id, seed, nCode | nOver << 16, then the
     * code words and the override pairs (tools/fuzzall.js caseWords / caseOver, as buildExe lays out the table). Ends at a header that
     * is not 'FEED' or when nothing arrives for ~10 s; then the host finishes as always (Done). The same scope as the DB-25 out. */
    if (dbOn && (flags & 0x20000000u)) {
        uint32_t fed = 0;
        hout("FEED on\n");
        for (;;) {
            uint32_t *h = TABLE;   /* the table's cases are done: its RAM holds the fed case */
            if (!db_input((uint8_t *)h, 16, 6000000)) { hout("FEED end: nothing came\n"); break; }
            if (h[0] != 0x44454546u) { hout("FEED end: header %x\n", h[0]); break; }
            const uint32_t nc = h[3] & 0xFFFFu, no = h[3] >> 16;
            if (nc > 8000 || no > 2000) { hout("FEED end: case too big %u %u\n", nc, no); break; }
            h[0] = h[1]; h[1] = h[2]; h[2] = nc; h[3] = no;   /* the table layout: id, seed, nCode, nOver, code, overrides */
            /* a case with no words asks for none: db_input of 0 bytes sends a request the Pico has nothing to answer ("cut short") */
            if (nc + 2 * no && !db_input((uint8_t *)(h + 4), 4 * (nc + 2 * no))) { hout("FEED end: case %u cut short\n", h[0]); break; }
            lite = (flags & 6) != 0; regsOnly = (flags & 4) != 0; dumpVram = (flags & 8) != 0;
            runCase(h, flags & 1);
            fed++;
        }
        hout("FEED cases %u\n", fed);
    }
    if (refOn && t2Check("RFR3")) { probeRefresh(); hout("RFR3 %u %u\n", refR0, ((uint32_t)e + 49152u - refR0) & 0xFFu); }
    if (flags & 0x80000000u) {                 /* THE CD MODE: the count, and the enable as found (the drive stays paused: the queue stops it) */
        hout("CD loads %u failed %u skipped %u, %u k cycles waiting on the drive\n", cdLoads, cdFails, cdSkipped, cdWaitK);
        if (cdBegun) { cdIdx(1); CDR[2] = cdIe0; cdIdx(0); }
    }
    DPCR = dpcr0; DICR = dicr0;
    /* WHAT GP1(00h) DOES NOT RESET, PUT BACK (2026-11-17, the GPU session through main: a fuzz job left the GPU's Timing Control
     * set on the PSone and the 7001, and every GPU timing test after read about a cycle dear; gpu-tri-scan is clean once it is 0).
     * wrap.s writes GP0(03h) 0 before every case too; here for whatever the last case left. Then the timers as found. */
    gpuWait(26);
    GP0 = 0x03000000u;
    /* the display mode and enable as found (DISP above): GPUSTAT bits 16-22 and 14 back into GP1(08h), bit 23 into GP1(03h) */
    GP1 = 0x08000000u | ((disp0 >> 17) & 3u) | (((disp0 >> 19) & 1u) << 2) | (((disp0 >> 20) & 1u) << 3) | (((disp0 >> 21) & 1u) << 4)
        | (((disp0 >> 22) & 1u) << 5) | (((disp0 >> 16) & 1u) << 6) | (((disp0 >> 14) & 1u) << 7);
    GP1 = 0x03000000u | ((disp0 >> 23) & 1u);
    for (int i = 0; i < 3; i++) { R16(0x1F801108u + i * 16) = ttgt[i]; R16(0x1F801104u + i * 16) = tmode[i]; }
    SPU(0x18C) = 0xFFFF; SPU(0x18E) = 0x00FF;
    for (int i = 0; i < 256; i++) R32(0x1F800000u + i * 4) = SCRSAVE[i];
    I_MASK = mask0;
    ExitCriticalSection();
    step(0x9F);
    if (flags & 0x08000030u) hout("DB25 bytes %u%s\n", dbBytes, dbOn ? "" : " (the stream went off)");
    hout("\nDone.\n");
    for (;;) {}
}
