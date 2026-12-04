/*
 * spu/spu-wqread3 - A READ BEHIND STORES TO THE SPU'S CONTROL REGISTERS (SPUCNT, 1D90h, the transfer address, the FIFO port), its arrival
 * swept a cycle at a time (2026-12-03, the SPU session; PATH-TO-ACCURATE #10, the SCPH-7001 first).
 *
 * WHY. hwtests/spu-wqread and spu-wqread2 read exact on this core against the SCPH-7001 (46 / 46, 177 / 180 cells), but every store there
 * goes to a voice's volume and every SPU load is SPUSTAT. The 7001's shrinks of the fuzz corpus's worst SPU cases (experiments/spuwgap/
 * shrinkset.js; STATUS "A DMA4 read whose CHCR store beats the SPU's read-mode store ...") put their misses on reads behind OTHER stores:
 * 13500 #13's whole -7 warm is a load of 1DA6h behind stores to SPUCNT and 1D90h; in 12800 #20 a load of 1D8Ch right behind a manual
 * write's FIFO stores and mode-1 store costs the 7001 25 cycles, this core 10. And every SPU driver writes SPUCNT and polls SPUSTAT.
 *
 * WHAT IT DOES. spu-wqread2's frame unchanged (its run_at; interrupts off, sound muted, Timer 2 the system clock, the run started at an
 * exact count; five trials at scattered starts): the queue's stores, k = 0-8 nops, then the read(s).
 *   A queue k : d1/d2 x5   PART 3 (Timer 2 read twice: d1 the first less the start, d2 the second less the first)
 *   A queue k : d1/0  x5   PARTS 1-2 (an SPU load, then ONE Timer 2 read: d1 only)
 * Stores: C = sh SPUCNT (its own value back: mode 0, no change), M = sh 1D90h (FM, 0), A = sh 1DA6h (transfer address, 0), F = sh 1DA8h
 * (the manual-write FIFO, 0), S = sh voice 0's volume (spu-wqread2's S, the reference). Loads: P = lhu SPUSTAT (1DAEh), Q = lhu 1DA6h.
 *   PART 1 (spu-wqread3):  P, C P, M P, A P, F P
 *   PART 2 (spu-wqread3b): Q, C Q, M Q, S Q, C M Q   (13500 #13's own order last)
 *   PART 3 (spu-wqread3c): C, C C, M, A, F           (Timer 2 reads: which cycles each store closes)
 *   PART 4 (spu-wqread3d): S S Q, S S P, C M P, C S Q, S M Q   (added after the 7001's first run: of 135 cells only C M Q at k 0 differed,
 *                           17 against this core's 9, where spu-wqread2d's S S P is early on both - so: the load's target or the stores'?)
 *   PART 5 (spu-wqread3e): S K Q, S O Q, S N Q, S E Q, S V Q   (part 4 on the 7001: late only when the SECOND store is to 1D90h - C M P,
 *   PART 6 (spu-wqread3f): S C Q, S I Q, S A Q, S F Q, S R Q    S M Q; S S Q / S S P / C S Q early. Which registers do that? Second store
 *                           to KON, KOFF, NON, EON, main volume / SPUCNT, the IRQ address, the transfer address, the FIFO, reverb dAPF1)
 *   PART 7 (spu-wqread3g): S 84 Q, S A2 Q, S B0 Q, S B8 Q, S FE Q   (parts 5 / 6 on the 7001: every one of 1D80h-1DA8h late, voice and
 *                           reverb dAPF1 early - the block's edges: 1D84h, 1DA2h, 1DB0h, 1DB8h, 1DFEh)
 *   PART 8 (spu-wqread3h): C M Q, C M O Q, C M O N Q, S S M Q, C S M Q   (1D80h-1DBFh late, 1DC0h- early on the 7001; a hold on every
 *                           queued control store overshoots the scoreboard's long cases - deeper queues: does the load wait behind all?)
 *   PART 9 (spu-wqread3i): O n M Q, O n n M Q, O n n n M Q, S n n M Q, P O n n M Q   (part 8 on the 7001: yes, behind all, 45 / 45 for the
 *                           lander; the scoreboard's 900000-504 parts at KOFF, two instructions, 1D9Ah, SPUSTAT - gaps between the stores)
 *   PART 10 (spu-wqread3j): 900000-504's warm parting copied (an SPU load, a voice store, KON, KON, EON one or two instructions apart,
 *                           one more, the load: P S n K n K n n E n Q) and four cuts of it (part 9 parted nothing between the cores)
 *   PART 11 (spu-wqread3k): COLD - the I-cache flushed before each trial (A(44h), the fuzz host's fz_flush), so run_at's tail runs from
 *                           RAM: C M Q, S M Q, S S Q, C S Q, C M O Q (the fuzz corpus's cold SPU cases move both ways under the lander)
 *   PART 12 (spu-wqread3l): a manual write's end: FIFO stores, then SPUCNT mode 1 (U), then the load - F F F F U Q, F F U Q, U Q, S U Q,
 *                           and F F F F C Q (SPUCNT unchanged). The fuzz corpus's 16201 #57 (cold) parts there under the lander.
 *   PART 13 (spu-wqread3m): five and six control stores - more than the write buffer's four - adjacent and two instructions apart, and
 *                           five voice stores (16201 #57 through the fuzz host on the 7001: warm too, the lander over at a load behind five)
 *   PART 14 (spu-wqread3n): the instrument's own check - a load with no stores (Q, and Q behind five nops) at the first, middle and last
 *                           row, between S S S S S Q and C M O N Q: is the 2-cycle residual of parts 10 / 13 the start's alignment, row by row?
 *   PART 15 (spu-wqread3o): the LOAD's block - V = lhu voice 0's current volume (1C0Ch), W = lhu 1E5Ch (the current-volume block, the load
 *                           16201 #57 parts at): C M V, C M W, S S W, C M O N W, C M O N V (part 14 on the 7001: the residual was alignment)
 * Between trials (outside the timed window) the FIFO is emptied: mode 1 written (what F left drains to sound RAM 0000h, the capture
 * area), a wait, mode 0 back, the transfer address 0. Read by experiments/spu_wqread2.js (the same line format).
 * No assertions. Every wait is bounded. THE RULE: run here first: `node hwtests/run.js spu-wqread3 --ntsc --frames=3000 --quiet=2000`.
 */
#ifndef PART
#define PART 1
#endif
#include <common.h>
#include <psxapi.h>
#include <io.h>

#define T2_COUNT 0x1F801120u
#define T2_MODE  0x1F801124u
#define SPU(o) (0x1F801C00u + (o))

static uint32_t clk; static uint16_t lastT;
static inline uint32_t stamp(uint16_t t) { clk += (uint16_t)(t - lastT); lastT = t; return clk; }
static uint32_t now() { return stamp(read16(T2_COUNT)); }
static void idle(uint32_t c) { const uint32_t t0 = now(); while (now() - t0 < c) {} }

static volatile uint16_t sink[8] __attribute__((aligned(16)));

/* run_at(target, ram, cnt, tail): $a2 carries SPUCNT's value for the C store (spu-wqread2 passed 0 there, unused) */
extern "C" { unsigned long long run_at(uint32_t target, volatile uint16_t* ram, uint32_t cnt, const void* tail); }
#define S_ "  sh $t6, 0x1c00($t0)\n"
#define S2_ "  sh $t6, 0x1c02($t0)\n"
#define S3_ "  sh $t6, 0x1c10($t0)\n"
#define S4_ "  sh $t6, 0x1c12($t0)\n"
#define C_ "  sh $a2, 0x1daa($t0)\n"
#define C2 "  sh $a2, 0x1daa($t0)\n"
#define M_ "  sh $t6, 0x1d90($t0)\n"
#define A_ "  sh $t6, 0x1da6($t0)\n"
#define F_ "  sh $t6, 0x1da8($t0)\n"
#define K_ "  sh $t6, 0x1d88($t0)\n"   /* KON, 0: keys nothing */
#define O_ "  sh $t6, 0x1d8c($t0)\n"   /* KOFF, 0 */
#define NN_ "  sh $t6, 0x1d94($t0)\n"  /* NON, 0 */
#define E_ "  sh $t6, 0x1d98($t0)\n"   /* EON, 0 */
#define V_ "  sh $t6, 0x1d80($t0)\n"   /* main volume left, 0 (muted already) */
#define I_ "  sh $t6, 0x1da4($t0)\n"   /* the IRQ address, 0 (IRQ9 off: SPUCNT bit 6 clear) */
#define RV_ "  sh $t6, 0x1dc0($t0)\n"  /* reverb dAPF1, 0 (reverb off: SPUCNT bit 7 clear) */
#define X84_ "  sh $t6, 0x1d84($t0)\n" /* reverb output volume left, 0 */
#define XA2_ "  sh $t6, 0x1da2($t0)\n" /* mBASE, 0 (reverb off) */
#define XB0_ "  sh $t6, 0x1db0($t0)\n" /* CD volume left, 0 */
#define XB8_ "  sh $t6, 0x1db8($t0)\n" /* current main volume left (the read-back register), 0 */
#define XFE_ "  sh $t6, 0x1dfe($t0)\n" /* reverb vRIN, 0 (the reverb block's last) */
#define OR1_ "  ori $t9, $a2, 0x10\n"  /* part 12: SPUCNT with mode 1 (manual write), first in every row */
#define U_ "  sh $t9, 0x1daa($t0)\n"   /* SPUCNT mode 1: the manual transfer starts (settle() puts mode 0 back) */
#define N_ "  nop\n"
#define L_ "  lhu $v1, 0x1120($t0)\n"
#define M2 "  lhu $t7, 0x1120($t0)\n"
#define TAIL(name, body) ".globl tl_" name "\ntl_" name ":\n" body L_ M2 "  nop\n  sll $t7, $t7, 16\n  or $v1, $v1, $t7\n  jr $ra\n  move $v0, $zero\n"
#define P_ "  lhu $t8, 0x1dae($t0)\n"
#define Q_ "  lhu $t8, 0x1da6($t0)\n"
#define VL_ "  lhu $t8, 0x1c0c($t0)\n"  /* part 15: voice 0's current ADSR volume (the voice block) */
#define WL_ "  lhu $t8, 0x1e5c($t0)\n"  /* part 15: 1E5Ch, the current-volume block (16201 #57's load) */
#define TAILP(name, body, ld) ".globl tl_" name "\ntl_" name ":\n" body ld L_ "  nop\n  jr $ra\n  move $v0, $zero\n"
#define ROWL(p, b, ld) TAILP(p "_0", b, ld) TAILP(p "_1", b N_, ld) TAILP(p "_2", b N_ N_, ld) TAILP(p "_3", b N_ N_ N_, ld) TAILP(p "_4", b N_ N_ N_ N_, ld) \
    TAILP(p "_5", b N_ N_ N_ N_ N_, ld) TAILP(p "_6", b N_ N_ N_ N_ N_ N_, ld) TAILP(p "_7", b N_ N_ N_ N_ N_ N_ N_, ld) TAILP(p "_8", b N_ N_ N_ N_ N_ N_ N_ N_, ld)
#define ROW(p, b) TAIL(p "_0", b) TAIL(p "_1", b N_) TAIL(p "_2", b N_ N_) TAIL(p "_3", b N_ N_ N_) TAIL(p "_4", b N_ N_ N_ N_) \
    TAIL(p "_5", b N_ N_ N_ N_ N_) TAIL(p "_6", b N_ N_ N_ N_ N_ N_) TAIL(p "_7", b N_ N_ N_ N_ N_ N_ N_) TAIL(p "_8", b N_ N_ N_ N_ N_ N_ N_ N_)
__asm__(
    ".text\n.set push\n.set noreorder\n.set noat\n"
    ".globl run_at\n.type run_at,@function\nrun_at:\n"
    "  lui $t0, 0x1f80\n"
    "  andi $a0, $a0, 0xffff\n"
    "  move $t6, $zero\n"
    "  move $t7, $zero\n"
    "  move $v1, $zero\n"
    "1:\n"
    "  lhu $t1, 0x1120($t0)\n"
    "  nop\n"
    "  subu $t2, $a0, $t1\n"
    "  andi $t2, $t2, 0xffff\n"
    "  sltiu $t3, $t2, 0x4000\n"
    "  beqz $t3, 9f\n"
    "  sltiu $t3, $t2, 96\n"
    "  beqz $t3, 1b\n"
    "  nop\n"
    "  addiu $t2, $t2, -40\n"
    "  sll $t2, $t2, 2\n"
    "  la $t4, 8f\n"
    "  subu $t4, $t4, $t2\n"
    "  jr $t4\n"
    "  nop\n"
    "  .rept 64\n  nop\n  .endr\n"
    "8:\n"
    "  jr $a3\n"
    "  nop\n"
    "9:\n"
    "  jr $ra\n  li $v0, -1\n"
#if PART == 1
    ROWL("p", "", P_) ROWL("cp", C_, P_) ROWL("mp", M_, P_) ROWL("ap", A_, P_) ROWL("fp", F_, P_)
#elif PART == 2
    ROWL("q", "", Q_) ROWL("cq", C_, Q_) ROWL("mq", M_, Q_) ROWL("sq", S_, Q_) ROWL("cmq", C_ M_, Q_)
#elif PART == 4
    ROWL("ssq", S_ S2_, Q_) ROWL("ssp", S_ S2_, P_) ROWL("cmp", C_ M_, P_) ROWL("csq", C_ S_, Q_) ROWL("smq", S_ M_, Q_)
#elif PART == 5
    ROWL("skq", S_ K_, Q_) ROWL("soq", S_ O_, Q_) ROWL("snq", S_ NN_, Q_) ROWL("seq", S_ E_, Q_) ROWL("svq", S_ V_, Q_)
#elif PART == 6
    ROWL("scq", S_ C_, Q_) ROWL("siq", S_ I_, Q_) ROWL("saq", S_ A_, Q_) ROWL("sfq", S_ F_, Q_) ROWL("srq", S_ RV_, Q_)
#elif PART == 7
    ROWL("s84q", S_ X84_, Q_) ROWL("sa2q", S_ XA2_, Q_) ROWL("sb0q", S_ XB0_, Q_) ROWL("sb8q", S_ XB8_, Q_) ROWL("sfeq", S_ XFE_, Q_)
#elif PART == 8
    ROWL("ccq", C_ M_, Q_) ROWL("cccq", C_ M_ O_, Q_) ROWL("ccccq", C_ M_ O_ NN_, Q_) ROWL("sscq", S_ S2_ M_, Q_) ROWL("cscq", C_ S_ M_, Q_)
#elif PART == 9
    ROWL("cnc", O_ N_ M_, Q_) ROWL("cnnc", O_ N_ N_ M_, Q_) ROWL("cnnnc", O_ N_ N_ N_ M_, Q_) ROWL("snnc", S_ N_ N_ M_, Q_) ROWL("pcnnc", P_ O_ N_ N_ M_, Q_)
#elif PART == 10
    ROWL("r1", P_ S_ N_ K_ N_ K_ N_ N_ E_ N_, Q_) ROWL("r2", S_ N_ K_ N_ K_ N_ N_ E_ N_, Q_) ROWL("r3", S_ K_ K_ E_, Q_) ROWL("r4", K_ N_ K_ N_ N_ E_ N_, Q_) ROWL("r5", P_ S_ N_ K_ N_ K_ N_ N_ E_, Q_)
#elif PART == 11
    ROWL("kcmq", C_ M_, Q_) ROWL("ksmq", S_ M_, Q_) ROWL("kssq", S_ S2_, Q_) ROWL("kcsq", C_ S_, Q_) ROWL("kcmoq", C_ M_ O_, Q_)
#elif PART == 12
    ROWL("ffffuq", OR1_ F_ F_ F_ F_ U_, Q_) ROWL("ffuq", OR1_ F_ F_ U_, Q_) ROWL("uq", OR1_ U_, Q_) ROWL("suq", OR1_ S_ U_, Q_) ROWL("ffffcq", OR1_ F_ F_ F_ F_ C_, Q_)
#elif PART == 13
    ROWL("c5", C_ M_ O_ NN_ E_, Q_) ROWL("c6", C_ M_ O_ NN_ E_ V_, Q_) ROWL("g4", M_ N_ N_ O_ N_ N_ NN_ N_ N_ E_, Q_) ROWL("g5", M_ N_ N_ O_ N_ N_ NN_ N_ N_ E_ N_ N_ V_, Q_) ROWL("s5", S_ S2_ S3_ S4_ S_, Q_)
#elif PART == 14
    ROWL("z1", "", Q_) ROWL("x5", S_ S2_ S3_ S4_ S_, Q_) ROWL("z2", N_ N_ N_ N_ N_, Q_) ROWL("x4", C_ M_ O_ NN_, Q_) ROWL("z3", "", Q_)
#elif PART == 15
    ROWL("cmv", C_ M_, VL_) ROWL("cmw", C_ M_, WL_) ROWL("ssw", S_ S2_, WL_) ROWL("cmonw", C_ M_ O_ NN_, WL_) ROWL("cmonv", C_ M_ O_ NN_, VL_)
#else
    ROW("c", C_) ROW("cc", C_ C2) ROW("m", M_) ROW("a", A_) ROW("f", F_)
#endif
    ".set pop\n");
#define X9(p) extern "C" { extern const char tl_##p##_0[], tl_##p##_1[], tl_##p##_2[], tl_##p##_3[], tl_##p##_4[], tl_##p##_5[], tl_##p##_6[], tl_##p##_7[], tl_##p##_8[]; }
#define T9(p) { tl_##p##_0, tl_##p##_1, tl_##p##_2, tl_##p##_3, tl_##p##_4, tl_##p##_5, tl_##p##_6, tl_##p##_7, tl_##p##_8 }
struct Queue { const char* name; const void* tail[9]; };
#if PART == 1
X9(p) X9(cp) X9(mp) X9(ap) X9(fp)
static const Queue QS[] = { { "P", T9(p) }, { "C P", T9(cp) }, { "M P", T9(mp) }, { "A P", T9(ap) }, { "F P", T9(fp) } };
#define WARM tl_p_0
#elif PART == 2
X9(q) X9(cq) X9(mq) X9(sq) X9(cmq)
static const Queue QS[] = { { "Q", T9(q) }, { "C Q", T9(cq) }, { "M Q", T9(mq) }, { "S Q", T9(sq) }, { "C M Q", T9(cmq) } };
#define WARM tl_q_0
#elif PART == 4
X9(ssq) X9(ssp) X9(cmp) X9(csq) X9(smq)
static const Queue QS[] = { { "S S Q", T9(ssq) }, { "S S P", T9(ssp) }, { "C M P", T9(cmp) }, { "C S Q", T9(csq) }, { "S M Q", T9(smq) } };
#define WARM tl_ssq_0
#elif PART == 5
X9(skq) X9(soq) X9(snq) X9(seq) X9(svq)
static const Queue QS[] = { { "S K Q", T9(skq) }, { "S O Q", T9(soq) }, { "S N Q", T9(snq) }, { "S E Q", T9(seq) }, { "S V Q", T9(svq) } };
#define WARM tl_skq_0
#elif PART == 6
X9(scq) X9(siq) X9(saq) X9(sfq) X9(srq)
static const Queue QS[] = { { "S C Q", T9(scq) }, { "S I Q", T9(siq) }, { "S A Q", T9(saq) }, { "S F Q", T9(sfq) }, { "S R Q", T9(srq) } };
#define WARM tl_scq_0
#elif PART == 7
X9(s84q) X9(sa2q) X9(sb0q) X9(sb8q) X9(sfeq)
static const Queue QS[] = { { "S 84 Q", T9(s84q) }, { "S A2 Q", T9(sa2q) }, { "S B0 Q", T9(sb0q) }, { "S B8 Q", T9(sb8q) }, { "S FE Q", T9(sfeq) } };
#define WARM tl_s84q_0
#elif PART == 8
X9(ccq) X9(cccq) X9(ccccq) X9(sscq) X9(cscq)
static const Queue QS[] = { { "C M Q", T9(ccq) }, { "C M O Q", T9(cccq) }, { "C M O N Q", T9(ccccq) }, { "S S M Q", T9(sscq) }, { "C S M Q", T9(cscq) } };
#define WARM tl_ccq_0
#elif PART == 9
X9(cnc) X9(cnnc) X9(cnnnc) X9(snnc) X9(pcnnc)
static const Queue QS[] = { { "O n M Q", T9(cnc) }, { "O n n M Q", T9(cnnc) }, { "O n n n M Q", T9(cnnnc) }, { "S n n M Q", T9(snnc) }, { "P O n n M Q", T9(pcnnc) } };
#define WARM tl_cnc_0
#elif PART == 10
X9(r1) X9(r2) X9(r3) X9(r4) X9(r5)
static const Queue QS[] = { { "P S n K n K n n E n Q", T9(r1) }, { "S n K n K n n E n Q", T9(r2) }, { "S K K E Q", T9(r3) }, { "K n K n n E n Q", T9(r4) }, { "P S n K n K n n E Q", T9(r5) } };
#define WARM tl_r1_0
#elif PART == 11
X9(kcmq) X9(ksmq) X9(kssq) X9(kcsq) X9(kcmoq)
static const Queue QS[] = { { "cold C M Q", T9(kcmq) }, { "cold S M Q", T9(ksmq) }, { "cold S S Q", T9(kssq) }, { "cold C S Q", T9(kcsq) }, { "cold C M O Q", T9(kcmoq) } };
#define WARM tl_kcmq_0
#define COLD 1
#elif PART == 12
X9(ffffuq) X9(ffuq) X9(uq) X9(suq) X9(ffffcq)
static const Queue QS[] = { { "F F F F U Q", T9(ffffuq) }, { "F F U Q", T9(ffuq) }, { "U Q", T9(uq) }, { "S U Q", T9(suq) }, { "F F F F C Q", T9(ffffcq) } };
#define WARM tl_uq_0
#elif PART == 13
X9(c5) X9(c6) X9(g4) X9(g5) X9(s5)
static const Queue QS[] = { { "C M O N E Q", T9(c5) }, { "C M O N E V Q", T9(c6) }, { "M nn O nn N nn E Q", T9(g4) }, { "M nn O nn N nn E nn V Q", T9(g5) }, { "S S S S S Q", T9(s5) } };
#define WARM tl_c5_0
#elif PART == 14
X9(z1) X9(x5) X9(z2) X9(x4) X9(z3)
static const Queue QS[] = { { "Q (first)", T9(z1) }, { "S S S S S Q", T9(x5) }, { "n n n n n Q", T9(z2) }, { "C M O N Q", T9(x4) }, { "Q (last)", T9(z3) } };
#define WARM tl_z1_0
#elif PART == 15
X9(cmv) X9(cmw) X9(ssw) X9(cmonw) X9(cmonv)
static const Queue QS[] = { { "C M V", T9(cmv) }, { "C M W", T9(cmw) }, { "S S W", T9(ssw) }, { "C M O N W", T9(cmonw) }, { "C M O N V", T9(cmonv) } };
#define WARM tl_cmv_0
#else
X9(c) X9(cc) X9(m) X9(a) X9(f)
static const Queue QS[] = { { "C", T9(c) }, { "C C", T9(cc) }, { "M", T9(m) }, { "A", T9(a) }, { "F", T9(f) } };
#define WARM tl_c_0
#endif
#define NQ (sizeof(QS) / sizeof(QS[0]))
#ifndef COLD
#define COLD 0
#endif
/* COLD (part 11): the I-cache flushed before each trial (the BIOS's A(44h), as the fuzz host's fz_flush), so the tail runs cold */
#if COLD
extern "C" { void wq_flush(void); }
__asm__(".text\n.set push\n.set noreorder\n.globl wq_flush\nwq_flush:\n  li $t1, 0x44\n  j 0xA0\n  nop\n.set pop\n");
#endif

static uint16_t cnt;
/* the FIFO emptied and the transfer address put back, outside the timed window (F's halfwords drain to 0000h, the capture area) */
static void settle() {
    write16(SPU(0x1AA), (uint16_t)(cnt | 0x0010));
    for (int i = 0; i < 20000 && (read16(SPU(0x1AE)) & 0x0400); i++) { now(); }
    idle(3000);
    write16(SPU(0x1AA), cnt);
    for (int i = 0; i < 20000 && (read16(SPU(0x1AE)) & 0x003F) != (cnt & 0x3F); i++) { now(); }
    write16(SPU(0x1A6), 0);
    write16(SPU(0x190), 0);
}

static int16_t ad[NQ][9][5][2];
static void readTimes(unsigned q, int k) {
    const void* tail = QS[q].tail[k];
    for (int n = -2; n < 5; n++) {
        int16_t d1 = -1, d2 = -1;
        for (int tries = 0; tries < 4; tries++) {
            settle();
            idle(1500u + (uint32_t)((n + 2) * 211 + k * 37));
#if COLD
            wq_flush();
#endif
            const uint32_t target = now() + 2000u;
            while ((int32_t)(target - now()) > 700) {}
            const unsigned long long ret = run_at(target & 0xFFFF, sink, cnt, tail);
            now();
            if ((uint32_t)ret != 0) continue;
            const uint32_t v = (uint32_t)(ret >> 32);
            d1 = (int16_t)(((v & 0xFFFF) - (target & 0xFFFF)) & 0xFFFF);
            d2 = (int16_t)(((v >> 16) - (v & 0xFFFF)) & 0xFFFF);
            break;
        }
        if (n >= 0) { ad[q][k][n][0] = d1; ad[q][k][n][1] = d2; }
    }
}

int main() {
#if PART == 1
    printf("\nspu/spu-wqread3\n");
#elif PART == 2
    printf("\nspu/spu-wqread3b\n");
#elif PART == 4
    printf("\nspu/spu-wqread3d\n");
#elif PART == 5
    printf("\nspu/spu-wqread3e\n");
#elif PART == 6
    printf("\nspu/spu-wqread3f\n");
#elif PART == 7
    printf("\nspu/spu-wqread3g\n");
#elif PART == 8
    printf("\nspu/spu-wqread3h\n");
#elif PART == 9
    printf("\nspu/spu-wqread3i\n");
#elif PART == 10
    printf("\nspu/spu-wqread3j\n");
#elif PART == 11
    printf("\nspu/spu-wqread3k\n");
#elif PART == 12
    printf("\nspu/spu-wqread3l\n");
#elif PART == 13
    printf("\nspu/spu-wqread3m\n");
#elif PART == 14
    printf("\nspu/spu-wqread3n\n");
#elif PART == 15
    printf("\nspu/spu-wqread3o\n");
#else
    printf("\nspu/spu-wqread3c\n");
#endif
    printf("A read behind stores to SPUCNT / 1D90h / 1DA6h / the FIFO: A queue k : d1/d2 x5 (cycles). No assertions.\n\n");
    EnterCriticalSection();
    const uint16_t m2 = read16(T2_MODE);
    write16(T2_MODE, 0);
    lastT = read16(T2_COUNT); clk = 0;
    const uint32_t spuDelay = read32(0x1F801014), comDelay = read32(0x1F801020);
    write32(0x1F801014, 0x200931E1); write32(0x1F801020, 0x00031125);
    const uint16_t cnt0 = read16(SPU(0x1AA));
    cnt = (uint16_t)((cnt0 & ~0x0070) | 0xC000);   /* enabled, unmuted, IRQ off, mode 0 */
    write16(SPU(0x180), 0); write16(SPU(0x182), 0);
    write16(SPU(0x18C), 0xFFFF); write16(SPU(0x18E), 0x00FF);
    write16(SPU(0x1AA), cnt);
    idle(100000);
    for (int i = 0; i < 4; i++) { settle(); run_at((now() + 2000u) & 0xFFFF, sink, cnt, WARM); now(); }

    for (unsigned q = 0; q < NQ; q++) for (int k = 0; k < 9; k++) readTimes(q, k);

    write16(SPU(0x1AA), cnt0);
    write32(0x1F801014, spuDelay); write32(0x1F801020, comDelay);
    write16(T2_MODE, m2);
    ExitCriticalSection();
    printf("B found 1F801014h %08x 1F801020h %08x SPUCNT %04x; run at 200931e1 / 00031125, SPUCNT %04x\n", (unsigned)spuDelay, (unsigned)comDelay, (unsigned)cnt0, (unsigned)cnt);
    for (unsigned q = 0; q < NQ; q++) for (int k = 0; k < 9; k++) {
        printf("A %s %d :", QS[q].name, k);
        for (int n = 0; n < 5; n++) printf(" %d/%d", ad[q][k][n][0], ad[q][k][n][1]);
        printf("\n");
    }
#if PART == 1
    printf("\nspu/spu-wqread3: Done.\n");
#elif PART == 2
    printf("\nspu/spu-wqread3b: Done.\n");
#elif PART == 4
    printf("\nspu/spu-wqread3d: Done.\n");
#elif PART == 5
    printf("\nspu/spu-wqread3e: Done.\n");
#elif PART == 6
    printf("\nspu/spu-wqread3f: Done.\n");
#elif PART == 7
    printf("\nspu/spu-wqread3g: Done.\n");
#elif PART == 8
    printf("\nspu/spu-wqread3h: Done.\n");
#elif PART == 9
    printf("\nspu/spu-wqread3i: Done.\n");
#elif PART == 10
    printf("\nspu/spu-wqread3j: Done.\n");
#elif PART == 11
    printf("\nspu/spu-wqread3k: Done.\n");
#elif PART == 12
    printf("\nspu/spu-wqread3l: Done.\n");
#elif PART == 13
    printf("\nspu/spu-wqread3m: Done.\n");
#elif PART == 14
    printf("\nspu/spu-wqread3n: Done.\n");
#elif PART == 15
    printf("\nspu/spu-wqread3o: Done.\n");
#else
    printf("\nspu/spu-wqread3c: Done.\n");
#endif
    for (;;) VSync(0);
}
