'use strict';
// Eight more warm tests against the rules of finding 53, none of them used to make the rules: cells(test, text of a log) -> { key, v, P }. The instructions are built as each test's main.cpp builds them.
// A row's number is the least (or the commonest) of many runs; one that a refresh changed can't be told apart here.
//   node wider.js        prints the scores (SHOW=1: the misses)
const { item } = require('./blocks.js');
const I = (op, rs, rt, im) => ((op << 26) | (rs << 21) | (rt << 16) | (im & 0xffff)) >>> 0, R = (rs, rt, rd, f) => ((rs << 21) | (rt << 16) | (rd << 11) | f) >>> 0;
const LW = 0x23, LHU = 0x25, SW = 0x2B, SH = 0x29, SB = 0x28, IO = 0x1F800000, RAM = 0x100000, nops = (k) => new Array(k).fill(0);
const say = (words, base) => words.map((w) => (typeof w === 'number' ? item(w, undefined, base) : { ...item(w.w, w.a, base), ...(w.jmp ? { jmp: 1 } : {}), a: w.a }));
const first = (s) => parseInt(s, 10);
function* cells(test, t) {
  if (test === 'store-burst') { const B = { 25: IO, 24: RAM }, op = { ww: [SW, SW], wh: [SW, SH], hh: [SH, SH], bb: [SB, SB] };
    for (const m of t.matchAll(/^P (\d) D (-?\d+) W (\w\w) R (\d) K (\d) :((?: \d+(?:\/\d+)?)+)/gm)) for (const [j, x] of m[6].trim().split(' ').entries()) {
      const W = [I(LHU, 25, 11, 0x1120), ...nops(7), ...(+m[1] ? [I(SW, 24, 0, 0x400)] : []), I(op[m[3]][0], 24, 0, 0x200), I(op[m[3]][1], 24, 0, 0x200 + +m[2]), ...nops(j), ...(+m[4] ? [I(LW, 24, 12, m[4] === '1' ? 0xc0 : 0x800)] : []), ...nops(+m[5]), I(LHU, 25, 14, 0x1120), 0, 0, 0];
      yield { key: m[0].slice(0, 24) + ' j' + j, v: first(x), P: say(W, B) }; } return; }
  if (test === 'read-first' || test === 'read-first2') { const B = { 25: IO, 24: RAM }, RD = { T: [], N: [0], M: [I(LW, 24, 12, 0xc80)], G: [I(LW, 25, 12, 0x1814)], I: [I(LW, 25, 12, 0x1070)] };
    for (const m of t.matchAll(/^Q ([-ABC]+) R ([TMGIN]) J (\d) :((?: \d+(?:\/\d+)?)+)/gm)) for (const [k, x] of m[4].trim().split(' ').entries()) {
      const at = { A: 0x200, B: 0x600, C: 0xa00 }, st = [...m[1]].filter((c) => c !== '-').map((c) => I(SW, 24, 0, (at[c] += 4) - 4)), W = [I(LHU, 25, 11, 0x1120), ...nops(7), ...st, ...nops(+m[3]), ...RD[m[2]], ...nops(k), I(LHU, 25, 14, 0x1120), 0, 0, 0];
      yield { key: m[0].slice(0, 16) + ' k' + k, v: first(x), P: say(W, B) }; } return; }
  if (test === 'load2-use') { const B = { 25: IO, 24: RAM, 14: RAM + 0x8000 }, K = { bb: [I(0x24, 24, 12, 0), I(0x24, 24, 13, 4)], bf: [I(0x24, 24, 12, 0), I(0x24, 14, 13, 4)], ww: [I(LW, 24, 12, 0), I(LW, 24, 13, 4)], wi: [I(LW, 24, 12, 0), I(LHU, 25, 13, 0x1118)], iw: [I(LHU, 25, 12, 0x1118), I(LW, 24, 13, 0)] }, U = { non: 0, fst: R(12, 0, 11, 0x2a), snd: R(13, 0, 11, 0x2a), bth: R(13, 12, 11, 0x2a) };
    for (const q of t.matchAll(/^  K (\w\w) R (\w+) (.*)$/gm)) for (const m of q[3].matchAll(/m(\d)((?: \d+(?:\.\.\d+)?){4})/g)) for (const [g, x] of m[2].trim().split(' ').entries())
      yield { key: `K ${q[1]} R ${q[2]} m${m[1]} g${g}`, v: first(x), P: say([I(LHU, 25, 6, 0x1120), ...nops(6), ...K[q[1]], ...nops(+m[1]), U[q[2]], ...nops(g), I(LHU, 25, 7, 0x1120), 0, 0, 0], B) }; return; }
  if (test === 'io-stnrd2') { const B = { 25: IO, 24: RAM }, st = (s, k) => new Array(k).fill(s === 'tim' ? I(SW, 25, 10, 0x1118) : I(SW, 25, 8, 0x1018)), L = I(LW, 24, 12, 0), Wr = (i) => I(SW, 24, 0, 4 * i);
    for (const m of t.matchAll(/^  A P (\d) Q (\d) S (\w+) R (\w+) (.*)$/gm)) for (const q of m[5].matchAll(/k(\d) (\S+) (\S+)/g)) for (const g of [0, 1]) {
      const W = [I(LHU, 25, 6, 0x1120), ...nops(6), L, ...(+m[1] ? [0, 0x01806824] : []), ...nops(+m[2]), ...st(m[3], +q[1]), m[4] === 'ist' ? I(LW, 25, 11, 0x1070) : m[4] === 'mem' ? I(LW, 25, 11, 0x1020) : 0, ...nops(g), I(LHU, 25, 7, 0x1120), 0, 0, 0];
      yield { key: m[0].slice(0, 24) + ' k' + q[1] + ' g' + g, v: first(q[2 + g]), P: say(W, B) }; } return; }
  if (test === 'bus-stval') { const B = { 24: IO, 4: RAM };
    for (const m of t.matchAll(/^  S (ram|die) +L (--|ram|die) +V (--|oth|val) +H (\d) +(.*)$/gm)) for (const [d, x] of m[5].trim().split(/ +/).entries()) {
      const W = nops(29 + d), s = m[1] === 'ram', r = m[3] === 'val' ? 11 : 12, h = +m[4]; W[0] = I(LHU, 24, 3, 0x1120); if (m[2] !== '--') W[16 - h] = m[2] === 'ram' ? I(LW, 4, r, 256) : I(LHU, 24, r, 0x1118);
      W[16] = s ? I(SW, 4, 11, 128) : I(SW, 24, 11, 0x1080); W[17 + d] = s ? I(LW, 4, 8, 0) : I(LW, 24, 8, 0x1080); W[19 + d] = R(8, 8, 13, 0x25); W[20 + d] = I(LHU, 24, 7, 0x1120); W[23 + d] = R(7, 3, 2, 0x23);
      yield { key: m[0].slice(0, 26) + ' d' + d, v: first(x), P: say(W.slice(0, 25 + d), B) }; } return; }
  if (test === 'bus-slotst') { const B = { 24: IO, 25: IO, 4: RAM }, K = { '--': 0, sw: I(SW, 4, 0, 128), swt: I(SW, 24, 0, 0x1128), gp0: I(SW, 24, 0, 0x1810), sws: I(SW, 25, 0, 0) }, A = { '--': 0, ram: I(LW, 4, 8, 0), ist: I(LW, 24, 8, 0x1070) }, use = R(8, 8, 13, 0x25);
    for (const m of t.matchAll(/^  ([OL]) A (--|ram|ist) +K (--|swt|sws|sw|gp0) +P (slot|bef|str) +(.*)$/gm)) for (const [d, x] of m[5].trim().split(/ +/).entries()) {
      const W = [], put = (w, a, jmp) => W.push({ w, a, jmp }), k = K[m[3]]; put(I(LHU, 24, 3, 0x1120), 4); let a = 5;
      if (m[1] === 'O') { while (a < 15) put(0, a++); put(m[4] === 'bef' ? k : 0, a++); if (m[4] === 'str') { put(0, a++); put(k, a++); } else { put(I(4, 0, 0, 0), a++, 1); put(m[4] === 'slot' ? k : 0, a++); a = 24; } for (let i = 0; i < d; i++) put(0, a++); for (const w of [A[m[2]], 0, use]) put(w, a++); }
      else { while (a < 16) put(0, a++); for (let i = 0; i < 32; i++) { a = 16; for (const w of [A[m[2]], 0, use]) put(w, a++); for (let j = 0; j < d; j++) put(0, a++); put(I(9, 9, 9, -1), a++); put(0, a++); put(m[4] === 'bef' ? k : 0, a++); put(I(5, 9, 0, 0), a++, i < 31); put(m[4] === 'slot' ? k : 0, a++); } for (let i = 0; i < 4; i++) put(0, a++); }
      for (const w of [I(LHU, 24, 7, 0x1120), 0, 0, 0]) put(w, a++); yield { key: m[0].slice(0, 26) + ' d' + d, v: first(x), P: say(W, B) }; } return; }
  if (test === 'mul-grid') { // rows of rs, thirteen values of rt each: the wait is 1 + the multiply's cycles less 4, and doesn't depend on rt
    let sign = null; const lat = (s, x) => { const v = s && x >>> 31 ? ~x >>> 0 : x; return v < 0x800 ? 7 : v < 0x100000 ? 10 : 14; };
    for (const L of t.split('\n')) { let m; if ((m = /^(multu?), K = 0:/.exec(L))) sign = m[1] === 'mult'; else if (/^K =/.test(L)) sign = null; else if (sign !== null && (m = /^([\da-f]{8}):((?: +\d+)+)$/.exec(L.trimEnd()))) for (const [i, x] of m[2].trim().split(/ +/).entries()) yield { key: (sign ? 'mult ' : 'multu ') + m[1] + ' ' + i, v: +x, says: lat(sign, parseInt(m[1], 16)) - 3 }; } }
}
const TESTS = ['store-burst', 'read-first', 'read-first2', 'load2-use', 'io-stnrd2', 'bus-stval', 'bus-slotst', 'mul-grid'];
module.exports = { cells, TESTS };
if (require.main === module) { const E = require('./engine.js'), { run } = require('./cputime.js'); for (const t of TESTS) for (const p of E.logs(t).slice(0, 4)) { const r = { n: 0, ok: 0, one: 0, lo: 0, hi: 0 }; for (const c of cells(t, E.text(p))) { const o = c.P && run(c.P), e = c.v - (c.P ? o[o.length - 1] - o[0] : c.says); r.n++; r.ok += e === 0; r.one += Math.abs(e) < 2; r.lo = Math.min(r.lo, e); r.hi = Math.max(r.hi, e); if (e && process.env.SHOW) console.log(c.key, 'console', c.v, 'off', e); } console.log(t, p.split('/').slice(-3, -1).join('/'), JSON.stringify(r)); } }
