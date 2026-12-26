'use strict';
// experiments/busvalue/bvcases.js - the bus-latch probes' cases (2026-11-15). Three exes for the fuzzer's lite host (bvlib.js):
//   bv1  WHERE THE LATCH'S WORD COMES FROM in cold and warm code: nothing / a RAM load / a RAM store / a Timer 1 store / a GPUSTAT
//        read, then k fillers, then the empty MDEC read (or I_MASK as a word), at each of the four places in an I-cache line.
//   bv2  THE STORE'S WINDOW: every kind of store and k fillers; then what may sit between a store and the read - an I/O read,
//        another empty read, a scratchpad access, a multiply's or a divide's wait (cycles with no instruction), a slow SPU read,
//        a RAM load, a second store; a ROM load before the read.
//   bv3  WHEN THE MDEC HAS A WORD FOR THE CPU: a one-macroblock command stored by the CPU, a wait of 2c cycles, then status, data,
//        status, data - at 24 / 15 / 8 / 4 bpp, and fuzz 902-1's own stream.
// What each case's read is expected to show is not written here: the consoles say (bvscore.js prints them beside a core).
const { I, Rr, REG: R, FILL, Probe } = require('./bvlib.js');
const fill = (k) => Array(k).fill(FILL);
const li = (reg, v) => [I(15, 0, reg, v >>> 16), I(13, reg, reg, v & 0xFFFF)];
const rdMdec = (rt) => I(35, R.s1, rt, 0x820), rdImask = (rt) => I(35, R.s1, rt, 0x074), rdStat = (rt) => I(35, R.s1, rt, 0x824);
const LD = I(35, R.s0, R.t1, 0x40), ST = I(43, R.s0, R.t0, 0x50), T1ST = I(43, R.s1, R.t0, 0x118), GPUSTAT = I(35, R.s1, R.t1, 0x814);

function bv1() {
  const p = new Probe('bv1');
  const X = { none: [], ramLoad: [LD], ramStore: [ST], t1Store: [T1ST], gpustat: [GPUSTAT] };
  for (const [xn, xw] of Object.entries(X)) for (let k = 0; k <= 4; k++) for (let pre = 4; pre <= 7; pre++) {
    p.add(`${xn}.k${k}.p${pre - 4}.mdec`, [...xw, ...fill(k), rdMdec(R.s4)], ['s4'], { pre });
    if (pre === 4) p.add(`${xn}.k${k}.p0.imask`, [...xw, ...fill(k), rdImask(R.s4)], ['s4'], { pre });
  }
  p.add('e', [I(35, R.sp, R.s4, 0)], ['s4'], { note: "the wrapper's 0(sp): Timer 2 as main() read it, the last RAM load before a case" });
  p.add('bare', [rdMdec(R.s4), rdMdec(R.s5)], ['s4', 's5'], { prelude: false, pre: 0, note: 'no prelude: the latch as the wrapper leaves it' });
  p.add('bare6', [rdMdec(R.a2), rdMdec(R.t0), rdMdec(R.a3), rdMdec(R.a0), rdMdec(R.t5), rdMdec(R.t4)], ['a2', 't0', 'a3', 'a0', 't5', 't4'], { prelude: false, pre: 0, note: 'fuzz 902-8, padded' });
  return p;
}

function bv2() {
  const p = new Probe('bv2');
  const S = {
    ramSW: I(43, R.s0, R.t0, 0x50), ramSWu: I(43, R.s3, R.t0, 0x50), ramSH0: I(41, R.s0, R.t0, 0x50), ramSH2: I(41, R.s0, R.t0, 0x52),
    ramSB0: I(40, R.s0, R.t0, 0x50), ramSB1: I(40, R.s0, R.t0, 0x51), ramSB2: I(40, R.s0, R.t0, 0x52), ramSB3: I(40, R.s0, R.t0, 0x53),
    ramSWL1: I(42, R.s0, R.t0, 0x51), ramSWR1: I(46, R.s0, R.t0, 0x51), spadSW: I(43, R.s2, R.t0, 0x50),
    t1SW: T1ST, t1SH: I(41, R.s1, R.t0, 0x118), t0SH: I(41, R.s1, R.t0, 0x108), gp0SW: I(43, R.s1, R.t2, 0x810), spuSH: I(41, R.s1, R.t0, 0xD84),
    dicr0: I(43, R.s1, 0, 0x0F4), dicrA: I(43, R.s1, R.t3, 0x0F4), dicrB: I(43, R.s1, R.t4, 0x0F4), dpcr: I(43, R.s1, R.t5, 0x0F0),
    istat0: I(43, R.s1, 0, 0x070), imask: I(43, R.s1, R.t7, 0x074), mdecCtl: I(43, R.s1, R.a3, 0x824), mdecCmd: I(43, R.s1, R.t0, 0x820),
  };
  const over = [[(2 << 28) | R.a3, 0x60000000]];
  for (const [sn, sw] of Object.entries(S)) for (let k = 0; k <= 3; k++) p.add(`${sn}.k${k}`, [sw, ...fill(k), rdMdec(R.s4)], ['s4'], { over });
  const MULT = Rr(R.v0, R.v1, 0, 0, 0x18), DIV = Rr(R.v0, R.v1, 0, 0, 0x1A), MFLO = Rr(0, 0, R.t8, 0, 0x12);
  const SPL = I(35, R.s2, R.t1, 0x48), SPS = I(43, R.s2, R.t6, 0x54), ST2 = I(43, R.s0, R.t6, 0x54), SPURD = I(37, R.s1, R.t1, 0xDAA), T0ST2 = I(43, R.s1, R.t6, 0x108);
  const B = {
    'st.gpu.rd': [[ST, I(35, R.s1, R.s5, 0x814), rdMdec(R.s4)], ['s4']],
    't1.gpu.rd': [[T1ST, I(35, R.s1, R.s5, 0x814), rdMdec(R.s4)], ['s4']],
    'st.rd4': [[ST, rdMdec(R.s5), rdMdec(R.s4), rdMdec(R.s6), rdMdec(R.s7)], ['s5', 's4', 's6', 's7']],
    't1.rd3': [[T1ST, rdMdec(R.s5), rdMdec(R.s4), rdMdec(R.s6)], ['s5', 's4', 's6']],
    'st.f.rd2': [[ST, FILL, rdMdec(R.s5), rdMdec(R.s4)], ['s5', 's4']],
    'st.imask.rd': [[ST, rdImask(R.s5), rdMdec(R.s4)], ['s5', 's4']],
    'st.spl.rd': [[ST, SPL, rdMdec(R.s4)], ['s4']], 'st.sps.rd': [[ST, SPS, rdMdec(R.s4)], ['s4']], 'st.sps.f.rd': [[ST, SPS, FILL, rdMdec(R.s4)], ['s4']],
    'mult.st.f.rd': [[MULT, ST, FILL, rdMdec(R.s4)], ['s4']], 'mult.st.mflo.rd': [[MULT, ST, MFLO, rdMdec(R.s4)], ['s4']],
    'mult.f.st.mflo.rd': [[MULT, FILL, ST, MFLO, rdMdec(R.s4)], ['s4']], 'mult.st.rd.mflo': [[MULT, ST, rdMdec(R.s4), MFLO], ['s4']],
    'div.st.f.rd': [[DIV, ST, FILL, rdMdec(R.s4)], ['s4']], 'div.st.mflo.rd': [[DIV, ST, MFLO, rdMdec(R.s4)], ['s4']],
    'mult.t1.mflo.rd': [[MULT, T1ST, MFLO, rdMdec(R.s4)], ['s4']], 'div.t1.mflo.rd': [[DIV, T1ST, MFLO, rdMdec(R.s4)], ['s4']],
    'div.mflo.st.rd': [[DIV, MFLO, ST, rdMdec(R.s4)], ['s4']],
    'st.spu.rd': [[ST, SPURD, rdMdec(R.s4)], ['s4']], 't1.spu.rd': [[T1ST, SPURD, rdMdec(R.s4)], ['s4']],
    'rd.rd': [[rdMdec(R.s5), rdMdec(R.s4)], ['s5', 's4']],
    'ld.rd.rd': [[LD, rdMdec(R.s5), rdMdec(R.s4)], ['s5', 's4']],
    'lbu.rd': [[I(36, R.s0, R.t1, 0x41), rdMdec(R.s4)], ['s4']], 'lwl.rd': [[I(34, R.s0, R.t1, 0x43), rdMdec(R.s4)], ['s4']], 'lwl.f.rd': [[I(34, R.s0, R.t1, 0x43), FILL, rdMdec(R.s4)], ['s4']],
    'lh.rd': [[I(33, R.s0, R.t1, 0x42), rdMdec(R.s4)], ['s4']],
  };
  for (let k = 0; k <= 2; k++) B[`st.ld.k${k}`] = [[ST, LD, ...fill(k), rdMdec(R.s4)], ['s4']];
  for (let k = 0; k <= 3; k++) B[`ld.st.k${k}`] = [[LD, ST, ...fill(k), rdMdec(R.s4)], ['s4']];
  for (let k = 0; k <= 3; k++) B[`st.st2.k${k}`] = [[ST, ST2, ...fill(k), rdMdec(R.s4)], ['s4']];
  for (let k = 0; k <= 2; k++) B[`st.f.st2.k${k}`] = [[ST, FILL, ST2, ...fill(k), rdMdec(R.s4)], ['s4']];
  for (let k = 0; k <= 2; k++) B[`t1.t0.k${k}`] = [[T1ST, T0ST2, ...fill(k), rdMdec(R.s4)], ['s4']];
  for (let k = 0; k <= 2; k++) B[`st.t1.k${k}`] = [[ST2, T1ST, ...fill(k), rdMdec(R.s4)], ['s4']];
  /* a ROM load before the read: t9 is the word (or byte) the ROM gave */
  for (let k = 0; k <= 2; k++) B[`rom.lw.k${k}`] = [[I(15, 0, R.at, 0xBFC0), I(35, R.at, R.t9, 0x0100), ...fill(k), rdMdec(R.s4)], ['s4', 't9']];
  for (let k = 0; k <= 1; k++) B[`rom.lbu.k${k}`] = [[I(15, 0, R.at, 0xBFC0), I(36, R.at, R.t9, 0x0101), ...fill(k), rdMdec(R.s4)], ['s4', 't9']];
  for (const [key, [body, watch]] of Object.entries(B)) p.add(key, body, watch, { over });
  return p;
}

function bv3() {
  const p = new Probe('bv3');
  const mdecW = (v) => [...li(R.at, v), I(43, R.s1, R.at, 0x820)];
  const wait = (c) => (c ? [I(9, 0, R.t9, c), I(5, R.t9, 0, 0xFFFF), I(9, R.t9, R.t9, 0xFFFF)] : []);   // 2 (c + 1) cycles warm
  const reads = [rdStat(R.s5), rdMdec(R.s4), rdStat(R.s6), rdMdec(R.s7)], W = ['s5', 's4', 's6', 's7'];
  const CS = [0, 25, 50, 100, 150, 200, 250, 300, 400, 500, 600, 700, 800, 900, 1000, 1100, 1250, 1500, 2000, 3000];
  const block = [...Array(6)].flatMap(() => mdecW(0xFE000450));
  for (const [dn, cmd] of [['24', 0x30000006], ['15', 0x38000006], ['8', 0x28000006], ['4', 0x20000006]])
    for (const c of CS) p.add(`d${dn}.c${c}`, [...mdecW(cmd), ...block, ...wait(c), ...reads], W);
  for (const c of [0, 500, 1000, 1500, 3000]) p.add(`d24en.c${c}`, [...li(R.at, 0x60000000), I(43, R.s1, R.at, 0x824), ...mdecW(0x30000006), ...block, ...wait(c), ...reads], W);
  /* two macroblocks, so a word is behind the first */
  for (const c of [0, 1000, 2000, 3000]) p.add(`d24x2.c${c}`, [...mdecW(0x3000000C), ...block, ...block, ...wait(c), ...reads], W);
  /* fuzz 902-1's stream: 3E000008h and eight words that end no macroblock */
  const f902 = [0x3E000008, 0xFE0071EB, 0x99BCFE00, 0xCC0E14F1, 0xE402960B, 0xCC1E6011, 0xFE00AD72, 0xD83DFE00, 0xE08467A0].flatMap(mdecW);
  for (const c of [0, 500, 1000, 2000, 3000]) p.add(`f902.c${c}`, [...f902, ...wait(c), ...reads], W);
  return p;
}
function bv4() {
  const p = new Probe('bv4');
  const over = [[(2 << 28) | R.a0, 0xC001D00D], [(2 << 28) | R.a1, 0x0BADF00D], [(2 << 28) | R.a2, 0x7E57AB1E], [(2 << 28) | R.s6, 0x5A5ABFFF], [(2 << 28) | R.s7, 0xA5A50000]];
  /* A. runs of stores: what the bus shows k fillers behind the last. R RAM (one 1 KB block), I a timer target, S the SPU, G GP0 */
  const W = { R1: I(43, R.s0, R.t0, 0x50), R2: I(43, R.s0, R.t6, 0x54), R3: I(43, R.s0, R.a0, 0x58), R4: I(43, R.s0, R.a1, 0x5C),
    I1: T1ST, I2: I(43, R.s1, R.t6, 0x108), I3: I(43, R.s1, R.a0, 0x118), S1: I(41, R.s1, R.a2, 0xD84), G1: I(43, R.s1, R.t2, 0x810), F: FILL };
  const runs = { 'R1.R2': 5, 'R1.R2.R3': 5, 'R1.R2.R3.R4': 6, 'R1.F.R2': 3, 'R1.F.F.R2': 3, 'I1.I2': 4, 'I1.I2.I3': 5, 'I1.F.I2': 3, 'R2.I1': 6, 'I1.R2': 4,
    'S1.I1': 5, 'S1.R1': 4, 'I1.S1': 4, 'G1.I1': 4, 'R2.R3.I1': 7, 'I1': 4, 'R1': 4, 'S1': 4 };
  for (const [pat, kmax] of Object.entries(runs)) for (let k = 0; k <= kmax; k++) p.add(`ms.${pat}.k${k}`, [...pat.split('.').map((x) => W[x]), ...fill(k), rdMdec(R.s4)], ['s4'], { over });
  /* B. Timer 2's target, the value it has (BFFFh: the wrapper's clock keeps its period) under 5A5Ah - imask-upper's row, where the
   *    store still showed two fillers on. And the store at its line's first word (pre 7), imask-upper's shape. */
  const T2ST = I(43, R.s1, R.s6, 0x128);
  for (let k = 0; k <= 5; k++) p.add(`t2.k${k}`, [T2ST, ...fill(k), rdMdec(R.s4)], ['s4'], { over });
  for (let k = 0; k <= 4; k++) p.add(`t2.k${k}.w0.imask`, [T2ST, ...fill(k), rdImask(R.s4)], ['s4'], { over, pre: 7 });
  for (let k = 0; k <= 4; k++) p.add(`t1.k${k}.w0.imask`, [T1ST, ...fill(k), rdImask(R.s4)], ['s4'], { over, pre: 7 });
  /* C. a register read behind its own store (io-access-bitwidth's shape; imask-upper's first row) */
  const IMST = I(43, R.s1, R.s7, 0x074);
  for (let k = 0; k <= 3; k++) p.add(`imask.imask.k${k}`, [IMST, ...fill(k), rdImask(R.s4)], ['s4'], { over });
  for (let k = 0; k <= 3; k++) p.add(`imask.mdec.k${k}`, [IMST, ...fill(k), rdMdec(R.s4)], ['s4'], { over });
  for (let k = 0; k <= 2; k++) p.add(`t1tgt.t1tgt.k${k}`, [T1ST, ...fill(k), I(35, R.s1, R.s4, 0x118)], ['s4'], { over });
  for (let k = 0; k <= 2; k++) p.add(`t2tgt.t2tgt.k${k}`, [T2ST, ...fill(k), I(35, R.s1, R.s4, 0x128)], ['s4'], { over });
  for (let k = 0; k <= 2; k++) p.add(`t1tgt.imask.k${k}`, [T1ST, ...fill(k), rdImask(R.s4)], ['s4'], { over });
  /* D. Timer 1's count behind a write of its mode (0: the system clock, free) - the host's own anchor is Timer 2 read two
   *    instructions behind its mode write, from cold code at its line's first word */
  for (let pre = 4; pre <= 7; pre++) for (let k = 0; k <= 4; k++) p.add(`tcount.sw.k${k}.p${pre - 4}`, [I(43, R.s1, 0, 0x114), ...fill(k), I(37, R.s1, R.s4, 0x110)], ['s4'], { over, pre });
  for (let k = 0; k <= 4; k++) p.add(`tcount.sh.k${k}.p3`, [I(41, R.s1, 0, 0x114), ...fill(k), I(37, R.s1, R.s4, 0x110)], ['s4'], { over, pre: 7 });
  /* F. an open read behind a read of a register that answers */
  const DR = { mdecstat: rdStat(R.s5), istat: I(35, R.s1, R.s5, 0x070), dicr: I(35, R.s1, R.s5, 0x0F4), t1count: I(35, R.s1, R.s5, 0x110), gpuread: I(35, R.s1, R.s5, 0x810) };
  for (const [dn, dw] of Object.entries(DR)) for (let k = 0; k <= 1; k++) p.add(`drv.${dn}.k${k}`, [dw, ...fill(k), rdMdec(R.s4)], ['s5', 's4'], { over });
  return p;
}

function bv5() {
  const p = new Probe('bv5');
  const mdecW = (v) => [...li(R.at, v), I(43, R.s1, R.at, 0x820)];
  const wait = (c) => (c ? [I(9, 0, R.t9, c), I(5, R.t9, 0, 0xFFFF), I(9, R.t9, R.t9, 0xFFFF)] : []);
  const block = [...Array(6)].flatMap(() => mdecW(0xFE000450));
  const steps = (a, b, d) => { const o = []; for (let c = a; c <= b; c += d) o.push(c); return o; };
  /* the first word's time in 20-cycle steps (10 at 8 bpp): the data port alone, then the status */
  for (const [dn, cmd, cs] of [['24', 0x30000006, steps(700, 800, 10)], ['15', 0x38000006, steps(700, 800, 10)], ['8', 0x28000006, steps(250, 300, 5)], ['4', 0x20000006, steps(400, 500, 10)]])
    for (const c of cs) p.add(`d${dn}.c${c}`, [...mdecW(cmd), ...block, ...wait(c), rdMdec(R.s4), rdStat(R.s5)], ['s4', 's5']);
  /* how long the first quadrant's words last when nothing more comes: 8 reads back to back, late */
  p.add('d24.late8', [...mdecW(0x30000006), ...block, ...wait(1500), ...[R.s4, R.s5, R.s6, R.s7, R.t8, R.a0, R.a1, R.a2].map(rdMdec)], ['s4', 's5', 's6', 's7', 't8', 'a0', 'a1', 'a2']);
  p.add('d15.late8', [...mdecW(0x38000006), ...block, ...wait(1500), ...[R.s4, R.s5, R.s6, R.s7, R.t8, R.a0, R.a1, R.a2].map(rdMdec)], ['s4', 's5', 's6', 's7', 't8', 'a0', 'a1', 'a2']);
  return p;
}
function bv6() {
  /* A STORE IN A RETURN'S DELAY SLOT, THE READ AT THE RETURN ADDRESS (ps1-tests' cpu/io-access-bitwidth: its console read the store's
   * word there, 12345678h, with the next line still to fill). The stub sits in the case's second line (jr ra at word 2, the store at
   * word 3, as that test's sb stub), called once first so its line is cached; then, in a cold line: [sw 0 -> T1 target] [bal stub]
   * [filler] [the read at word 3], the next line cold. And the same store and read with no call between, as bv1 had them. */
  const p = new Probe('bv6');
  const SAVE = Rr(0, R.ra, R.t9, 0, 0x25), REST = Rr(0, R.t9, R.ra, 0, 0x25), BAL = (from, to) => I(1, 0, 0x11, to - (from + 1)), SKIP = I(4, 0, 0, 6);
  const mk = (stub, lineA) => [SAVE, SKIP, FILL, FILL, FILL, FILL, JR, stub, BAL(8, 6), FILL, I(35, R.s0, R.t1, 0x48), FILL, FILL, FILL, FILL, FILL, ...lineA(16), REST];
  const JRW = 0x03E00008, SB = I(40, R.s1, R.t0, 0x118), SW = I(43, R.s1, R.t0, 0x118), RSW = I(43, R.s0, R.t0, 0x50), CLR = I(43, R.s1, 0, 0x118), RDT = I(35, R.s1, R.s4, 0x118);
  const opts = { prelude: false, pre: 0 };
  const call = (rd, first) => (i) => [first, BAL(i + 1, 6), FILL, rd];
  for (const [sn, st] of [['sbT1', SB], ['swT1', SW], ['swRAM', RSW]]) for (const [rn, rd] of [['t1', RDT], ['mdec', rdMdec(R.s4)]]) {
    p.add(`ret.${sn}.${rn}`, mk(st, call(rd, CLR)).map((x) => (x === JR ? JRW : x)), ['s4'], opts);
    p.add(`ret.${sn}.${rn}.noclr`, mk(st, call(rd, FILL)).map((x) => (x === JR ? JRW : x)), ['s4'], opts);
    p.add(`flat.${sn}.${rn}`, mk(st, () => [CLR, FILL, st, rd]).map((x) => (x === JR ? JRW : x)), ['s4'], opts);
  }
  /* the read a filler behind the return, and at its line's third word (the next line's fill two fetches on) */
  p.add('ret.sbT1.mdec.d2', mk(SB, (i) => [BAL(i, 6), FILL, FILL, rdMdec(R.s4)]).map((x) => (x === JR ? JRW : x)), ['s4'], opts);
  p.add('ret.sbT1.mdec.w2', mk(SB, (i) => [BAL(i, 6), FILL, rdMdec(R.s4), FILL]).map((x) => (x === JR ? JRW : x)), ['s4'], opts);
  p.add('ret.swRAM.mdec.w2', mk(RSW, (i) => [BAL(i, 6), FILL, rdMdec(R.s4), FILL]).map((x) => (x === JR ? JRW : x)), ['s4'], opts);
  return p;
}
const JR = Symbol('jr');
function bv7() {
  /* A REGISTER READ INSIDE A CALLED ROUTINE, A STORE IN THE CALL'S DELAY SLOT, A COLD LINE BEHIND THE RETURN (hwtests/slow-read's L
   * rows on the SCPH-1001, 2026-11-16: [jal read32 at its line's word 1] [sw v0 -> the stack] -> [lw I_MASK] [jr ra] [nop] -> the
   * line's last word -> the next line's fill: the console read that NEXT line's last word, 0040h, six times of six, where the
   * core's stPredRead stops at the routine's jr and gives the call's own line's). The routine sits in the case's second line and
   * is called once first, so its line is cached: A [read] [jr ra] [filler], B [filler] [read] [jr ra] [filler]. Then, in a cold
   * line, the call at word 0, 1 or 2 (the return lands at word 2, at word 3, or on the next line's first word), the store in
   * its delay slot or the word before the call, the line behind it cold; and the word at the return a filler or a RAM load. */
  const p = new Probe('bv7');
  const SAVE = Rr(0, R.ra, R.t9, 0, 0x25), REST = Rr(0, R.t9, R.ra, 0, 0x25), BAL = (from, to) => I(1, 0, 0x11, to - (from + 1)), SKIP = I(4, 0, 0, 6), JRW = 0x03E00008;
  const opts = { prelude: false, pre: 0 };
  const stubs = { A: (rd) => [rd, JRW, FILL, FILL], B: (rd) => [FILL, rd, JRW, FILL] };
  const mk = (stub, line) => [SAVE, SKIP, FILL, FILL, ...stub, BAL(8, 4), FILL, I(35, R.s0, R.t1, 0x48), FILL, FILL, FILL, FILL, FILL, ...line, REST];
  for (const [sn, st] of [['none', FILL], ['swRAM', I(43, R.s0, R.t0, 0x50)], ['swT1', T1ST]]) for (const [rn, rd] of [['imask', rdImask(R.s4)], ['mdec', rdMdec(R.s4)]])
    for (const stub of ['A', 'B']) for (const at of [0, 1, 2]) for (const sp of ['slot', 'before']) {
      if (sp === 'before' && (at === 0 || sn === 'none')) continue;
      const line = Array(8).fill(FILL);
      line[at] = BAL(16 + at, 4); line[sp === 'slot' ? at + 1 : at - 1] = st;
      p.add(`${sn}.${rn}.${stub}.c${at}.${sp}`, mk(stubs[stub](rd), line), ['s4'], opts);
      if (sp === 'slot' && stub === 'A' && rn === 'imask') { const l2 = line.slice(); l2[at + 2] = LD; p.add(`${sn}.${rn}.${stub}.c${at}.slot.ld`, mk(stubs[stub](rd), l2), ['s4'], opts); }
    }
  return p;
}
/* bv8 / bv9: A TIMER REGISTER READ AS A WORD BEHIND A STORE TO THAT TIMER (2026-11-17; the fuzzer's 8802-15, 9001-14, 9002-22, 8900-16:
 * `sw at,114h(s1)`, one or two instructions - a RAM load among them - then `lw 110h(s1)` read upper 0 on five consoles, where
 * the core gave the load's or a fill's word; the stored words' upper halves were 0, so a store's word and a plain 0 could not
 * be told apart). Here every stored word has its own upper half: T1 mode 1357h, T1 count 5A5Ah, T1 target 6B6Bh, T0 mode 2468h;
 * then nothing / 1-3 fillers / a RAM load (11223344h) with fillers either side; then the timer's count, its mode (or the other
 * timer's count), or the empty MDEC port - at each word of a line. bv8: T1's mode and count; bv9: T1's target and T0's mode. */
function bvTimer(name, stores) {
  const p = new Probe(name);
  const over = [[(2 << 28) | R.a0, 0x13570150], [(2 << 28) | R.a1, 0x2468031C], [(2 << 28) | R.a2, 0x5A5A0005], [(2 << 28) | R.a3, 0x6B6B1234]];
  const S = { m1: I(43, R.s1, R.a0, 0x114), c1: I(43, R.s1, R.a2, 0x110), g1: I(43, R.s1, R.a3, 0x118), m0: I(43, R.s1, R.a1, 0x104) };
  const M = { k0: [], k1: fill(1), k2: fill(2), k3: fill(3), ld: [LD], 'ld.f': [LD, FILL], 'f.ld': [FILL, LD], 'ld.f.f': [LD, FILL, FILL] };
  const rd = (off) => I(35, R.s1, R.s4, off);
  for (const sn of stores) for (const [mn, mw] of Object.entries(M)) for (let pre = 4; pre <= 7; pre++) {
    const reads = sn === 'm0' ? { cnt0: rd(0x100), cnt1: rd(0x110), mdec: rdMdec(R.s4) } : { cnt1: rd(0x110), mode1: rd(0x114), mdec: rdMdec(R.s4) };
    for (const [rn, rw] of Object.entries(reads)) p.add(`${sn}.${mn}.p${pre - 4}.${rn}`, [S[sn], ...mw, rw], ['s4'], { pre, over });
  }
  return p;
}
const bv8 = () => bvTimer('bv8', ['m1', 'c1']), bv9 = () => bvTimer('bv9', ['g1', 'm0']);
/* bv10: A DMA's WORDS ON THE LATCH (2026-11-17; the fuzzer's 10302-10, 10300-27, 10302-22: after an OTC the consoles read the CHCR
 * store's word, then 00FFFFFFh - the table's terminator, its last RAM write - where the core gave a fill's word; busValue had left
 * DMA "UNMEASURED and left out"). DMA6, the ordering table, n = 1, 4, 16 words written down from DATA+7F0h (each the address of the
 * one below, the last 00FFFFFFh), CHCR 11000002h stored last; then k = 0..5 fillers and three reads of the empty MDEC port - or
 * I_MASK as a word, or a RAM load first - at two places in a line. Also the three stores with the channel left OFF in DPCR's
 * place (CHCR without its start bit: 10000002h), so a store's word alone is beside each. */
function bv10() {
  const p = new Probe('bv10');
  const over = [[(2 << 28) | R.a1, 1], [(2 << 28) | R.a2, 0x11000002], [(2 << 28) | R.a3, 0x10000002], [(2 << 28) | R.t8, 4], [(2 << 28) | R.t9, 16]];
  const MADR = [I(9, R.s0, R.a0, 0x7F0), I(43, R.s1, R.a0, 0x0E0)], BCR = (r) => I(43, R.s1, r, 0x0E4), GO = I(43, R.s1, R.a2, 0x0E8), NOGO = I(43, R.s1, R.a3, 0x0E8);
  for (const [nn, nr] of [['n1', R.a1], ['n4', R.t8], ['n16', R.t9]]) for (let k = 0; k <= 5; k++) for (const pre of [4, 6]) {
    p.add(`otc.${nn}.k${k}.p${pre - 4}.mdec3`, [...MADR, BCR(nr), GO, ...fill(k), rdMdec(R.s4), rdMdec(R.s5), rdMdec(R.s6)], ['s4', 's5', 's6'], { pre, over });
    if (pre === 4) p.add(`otc.${nn}.k${k}.imask`, [...MADR, BCR(nr), GO, ...fill(k), rdImask(R.s4), rdMdec(R.s5)], ['s4', 's5'], { pre, over });
    if (pre === 4 && k <= 2) p.add(`otc.${nn}.k${k}.ld.mdec`, [...MADR, BCR(nr), GO, ...fill(k), LD, rdMdec(R.s4), rdMdec(R.s5)], ['s4', 's5'], { pre, over });
  }
  for (let k = 0; k <= 3; k++) p.add(`nogo.k${k}.mdec3`, [...MADR, BCR(R.t8), NOGO, ...fill(k), rdMdec(R.s4), rdMdec(R.s5), rdMdec(R.s6)], ['s4', 's5', 's6'], { over });
  /* the table read back after: the DMA ran (a RAM load of its last word, then the port) */
  p.add('otc.n4.readback', [...MADR, BCR(R.t8), GO, FILL, FILL, FILL, FILL, I(35, R.s0, R.s7, 0x7E4), FILL, FILL, FILL, rdMdec(R.s4)], ['s7', 's4'], { over });
  return p;
}
module.exports = { bv1, bv2, bv3, bv4, bv5, bv6, bv7, bv8, bv9, bv10 };
