'use strict';
// The tests that run small blocks of machine code, turned into what cputime.js takes: cells(test, text of a log) -> { key, cold, at, v, P }.
// The words are built as the test's source builds them. A log prints a checksum over them; a block whose checksum differs stops the reader. (cold-jump prints none.)
//   node blocks.js cold-save cold-lsl ...      prints the scores
const fs = require('fs'), path = require('path');
const I = (op, rs, rt, im) => ((op << 26) | (rs << 21) | (rt << 16) | (im & 0xffff)) >>> 0, R = (rs, rt, rd, f) => ((rs << 21) | (rt << 16) | (rd << 11) | f) >>> 0;
const LW = 0x23, LHU = 0x25, SW = 0x2B, SH = 0x29, S0 = 16, S1 = 17, S2 = 18, S3 = 19, T9 = 25, OUT = [5, 6, 7, 14], TM = (r) => I(LHU, S2, r, 0x120);
// what the base registers hold: two rows' worth of data 32 KB apart, the scratchpad, 1F801000h, the results
const BASE = { 16: 0x100000, 19: 0x108000, 17: 0x1F800000, 18: 0x1F801000, 25: 0x130000 };
const fnv = (a, h = 0x811C9DC5) => { for (const x of a) h = Math.imul(h ^ x, 0x01000193) >>> 0; return h; };
const isCop = (w) => [0x10, 0x12, 0x32, 0x3A].includes(w >>> 26);

// one word -> one instruction for cputime.js
function item(w, a, base = BASE) {
  const op = w >>> 26, rs = (w >>> 21) & 31, rt = (w >>> 16) & 31, rd = (w >>> 11) & 31, fn = w & 63, o = { k: 'nop', a, src: [rs, rt] };
  if (op >= 0x20) {
    const full = (base[rs] + ((w << 16) >> 16)) >>> 0, ad = full & 0x1FFFFFFF, store = op >= 0x28; if (!store && full >>> 29 === 5) o.unc = 1; o.b64 = ad >>> 6; if (!store) o.dst = rt;
    if (ad >= 0x1F800000 && ad < 0x1F800400) { o.k = 'spad'; if (store) o.sps = 1; } else if (ad >= 0x1F801000) o.k = store ? 'sio' : ad >= 0x1F801C00 ? 'spu' : 'io'; else { o.k = store ? 'st' : 'ram'; o.blk = ad >>> 10; }
    if (!store && ad === 0x1F801120) o.t2 = 1;
  } else if (op === 0 && (fn === 0x18 || fn === 0x19)) { o.k = 'mul'; o.lat = rs === 0 ? 7 : 14; }   // the blocks multiply zero or an address
  else if (op === 0 && (fn === 0x1A || fn === 0x1B)) { o.k = 'mul'; o.lat = 37; } else if (op === 0 && (fn === 0x11 || fn === 0x13)) o.k = 'mt';
  else if (op === 0 && (fn === 0x10 || fn === 0x12)) { o.k = 'mf'; o.w = rd; o.src = []; } else if (op === 0 && fn !== 8) o.w = rd; else if (op >= 8 && op < 16) o.w = rt;
  return o;
}
// the path through the code: a taken beq $0,$0 and jr t7 (to word `target`), up to the way back (jr t8)
function follow(code, target) {
  const P = []; let pc = 0, to = -1;
  for (let i = 0; i < 400 && pc < code.length; i++) {
    const w = code[pc], x = item(w, pc); P.push(x); const here = to; to = -1;
    if (w >>> 16 === 0x1000) to = pc + 1 + ((w << 16) >> 16); if (w === R(15, 0, 0, 8)) to = target; if (w === R(24, 0, 0, 8)) { P.push(item(code[pc + 1] || 0, pc + 1)); break; }
    if (to >= 0) x.jmp = 1; pc = here >= 0 ? here : pc + 1;
  }
  return P;
}
const lines = () => { const code = [], cold = []; return { code, cold, line: (c, a = 0, b = 0, d = 0, e = 0) => { cold.push(+c); code.push(a, b, d, e); } }; };
// the frame of the cold block tests: three cold lines, eight cached ones with the first timer read in the last, the block, two closing reads, the results stored
function frame(L, c) {
  const F = lines(), S = (r, o) => I(SW, T9, r, o); for (let i = 0; i < 3; i++) F.line(1); for (let i = 0; i < 7; i++) F.line(0); F.line(0, TM(15), 0, R(15, 0, 2, 0x21));
  for (const [cold, w] of L) F.line(cold, ...w);
  if (!c) { F.line(1, 0, TM(4)); F.line(1, 0, TM(3)); } else { F.line(1); F.line(0); F.line(0, 0, 0, 0, TM(4)); F.line(0, 0, 0, 0, TM(3)); }
  F.line(1); F.line(0, S(2, 0), S(3, 4), S(4, 8), S(5, 12)); F.line(0, S(6, 16), S(7, 20), S(14, 24), S(15, 28)); F.line(0, R(24, 0, 0, 8)); return F;
}
function warmFrame(x, c) { const z = (k) => new Array(k).fill(0); return { code: [...z(7), TM(15), 0, R(15, 0, 2, 0x21), 0, ...x, ...z(c), TM(4), ...z(7), TM(3), ...z(4), ...[2, 3, 4, 5, 6, 7, 14, 15].map((r, i) => I(SW, T9, r, 4 * i)), R(24, 0, 0, 8), 0] }; }
// 'C lA - sB / W T' -> lines of words, as the sources' block() does
function words(s) {
  let ld = 0, st = 0, tn = 0, last = 8; const T = (d) => 8 + (d % 6);
  return s.replace(/^\w+ (- )?/, '').split('/').map((l) => {
    const t = l.trim().split(/ +/), w = []; for (const x of t.slice(1)) {
      const a = x[0], b = x[1]; let v = 0;
      if (x === 'la') { last = T(ld++); v = I(LW, S0, last, 0x7C); } else if (a === 'l') { last = T(ld); v = b === 'S' ? I(LW, S1, last, 0x20) : b === 'G' ? I(LW, S2, last, 0x814) : b === 'P' ? I(LHU, S2, last, 0xDAE) : b === 'C' ? I(0x24, S2, last, 0x800) : b === 'R' ? I(LW, 20, last, 0x100 + 4 * ld) : b === 'D' ? I(LW, S2, last, 0x090) : I(LW, b === 'A' ? S0 : S3, last, 0x80 + 4 * ld); ld++; }
      else if (a === 'I') { last = T(ld++); v = I(LHU, S2, last, 0x70); } else if (a === 'T') { last = tn < 4 ? OUT[tn] : T(ld++); tn++; v = TM(last); }
      else if (a === 's') v = b === 'S' ? I(SW, S1, 0, 0x20) : b === 'G' ? I(SW, S2, 0, 0x810) : b === 'P' ? I(SH, S2, 0, 0xD70) : b === 'D' ? I(SW, S2, 0, 0x090) : I(SW, b === 'A' ? S0 : S3, 0, 0x40 + 4 * st++); else if (a === 'u') v = R(last, last, 1, 0x25); else if (a === 't') v = I(SH, S2, 0, 0x108);
      else if (a === 'b') v = I(4, 0, 0, 1);
      else if (a === 'j') v = I(4, 0, 0, +b * 4 + +x[2] - (w.length + 1));
      w.push(v);
    } while (w.length < 4) w.push(0); return [+(t[0] === 'C'), w];
  });
}
const SKIP = { on: 0 }, SLOW = / (sP|lC|lR)\b/;
const MEMO = {}, root = () => path.join(process.env.PS1_CONSOLE_TESTS || path.join(__dirname, '..', '..'), 'hwtests');
function blocksOf(test) {
  if (MEMO[test]) return MEMO[test]; const D = path.join(root(), test), inc = path.join(D, 'blocks.inc'), out = [];
  if (fs.existsSync(inc)) for (const m of fs.readFileSync(inc, 'utf8').matchAll(/\{ ([\d, ]+), \{ ([^}]+) \} \}/g)) {
    const h = m[1].split(',').map(Number), x = m[2].split(',').map(Number); if (h.length === 2) out.push({ warm: x.slice(0, h[0]) }); else out.push({ L: Array.from({ length: h[0] }, (_, l) => [(h[1] >> l) & 1, x.slice(4 * l, 4 * l + 4)]) });
  } else for (const m of fs.readFileSync(path.join(D, 'main.cpp'), 'utf8').matchAll(/^    "(\w\d+ (?:- )?[CW][^"]*)"/gm)) out.push({ L: words(m[1]), name: m[1].split(' ')[0], text: m[1] });
  return (MEMO[test] = out);
}
const check = (F, want, key) => { let h = fnv(F.code); if (F.cold) h = fnv(F.cold, h); if (h !== want) throw new Error('checksum of ' + key); };
// bus-coldop9: a store to the CD-ROM's Delay register, G no-ops, a byte read of I_MASK through KUSEG (0), KSEG0 (8) or KSEG1 (A), between two Timer 2 reads; cold (T) and cached (M), the store at word 16 + W. Its rows for the slow regions are not in here
function* segments(t) {
  for (const m of t.matchAll(/^ *([TM]) R die A (\w) B (\w) V (\d) G (\d) +(.*)$/gm)) for (const [w, x] of m[6].trim().split(/ +/).entries()) {
    const N = () => ({ k: 'nop', src: [0, 0] }), T = (d) => ({ k: 'io', t2: 1, dst: d, src: [25, d], b64: 0x7E0044 }), P = Array.from({ length: 8 }, N); P.push(T(3)); while (P.length < 16 + w) P.push(N());
    P.push({ k: 'sio', src: [15, 4], b64: 0x7E0040 }); for (let g = 0; g < +m[5]; g++) P.push(N()); P.push({ k: 'io', dst: 12, src: [24, 12], b64: 0x7E0041, ...(m[2] === 'A' ? { unc: 1 } : {}) }, N(), { k: 'nop', src: [12, 0], w: 12 }, N(), N(), T(7), N(), N(), N(), N());
    P.forEach((p, i) => { p.a = i; }); yield { key: m.slice(1, 6).join(' ') + ' W ' + w, v: +x.split('/')[0], P, cold: m[1] === 'T' ? Array(24).fill(1) : [], at: 1 }; }
}
function* cells(test, t) { if (test === 'bus-coldop9') { yield* segments(t); return; }
  if (test === 'next-rules') BASE[20] = 0xBF801000; else delete BASE[20];   // its s4: the registers through KSEG1
  if (test === 'left-three' || test === 'slow-store') SKIP.on = 1; else SKIP.on = 0;
  if (test === 'cold-save') {
    const store = (p, i) => (p === 'up' ? I(SW, S0, 0, 0x40 + 4 * i) : p === 'dn' ? I(SW, S0, 0, 0x70 - 4 * i) : p === 'al' ? I(SW, i & 1 ? S3 : S0, 0, 0x40 + 4 * i) : I(SW, S0, 0, 0x40 + 0x400 * i));
    for (const m of t.matchAll(/^([SU]) (\w\w) ([CW]) (\w+) w(\d) c(\d) h(\w+) +(.*)$/gm)) {
      const g = m[1] === 'S' ? +m[4][1] : 0, tail = m[1] === 'U' ? { lA: I(LW, S0, 8, 0x80), lB: I(LW, S3, 8, 0x80), IS: I(LHU, S2, 8, 0x70) }[m[4]] : 0, V = m[8].trim().split(' '); let h = 0x811C9DC5; const got = [];
      V.forEach((v, z) => {
        const body = new Array(64).fill(0); let k = +m[5]; for (let i = 0; i <= z; i++) { body[k] = store(m[2], i); k += 1 + g; } if (tail) body[k++] = tail; const end = tail ? k - 1 : k - 1 - g, L = [];
        for (let i = 0; i <= end; i += 4) L.push([+(m[3] === 'C'), body.slice(i, i + 4)]); const F = frame(L, +m[6]); h = fnv(F.cold, fnv(F.code, h)); const P = follow(F.code);
        v.split('/').forEach((x, i) => got.push({ key: `${m[0].slice(0, 17)} n${z + 1} ${i}`, cold: F.cold, at: 1 + i, v: +x, P }));
      });
      if (h !== parseInt(m[7], 16)) throw new Error('checksum of cold-save ' + m[0].slice(0, 20)); yield* got;
    } return;
  }
  if (test === 'cold-jump') {
    const beq = (f, to) => I(4, 0, 0, to - f - 1), la = (r, k) => I(LW, S0, r, 0x80 + 4 * k);
    const make = (W, C, e, to) => { W[0] = I(15, 0, 15, 0); W[1] = I(13, 15, 15, 0); W[4] = TM(2); W[4 * e] = I(SW, T9, 2, 0); W[4 * e + 1] = I(SW, T9, 3, 4); W[4 * e + 2] = I(SW, T9, 3, 8); W[4 * e + 4] = R(24, 0, 0, 8); return { cold: Array.from({ length: e + 2 }, (_, l) => C[l] || 0), P: follow(W.slice(0, 4 * (e + 2)), to) }; };
    for (const m of t.matchAll(/^([FSR]) (.*?)((?: +\d+)+)$/gm)) {
      // the last word of 'F' and 'R' may be a number too: take the count of values each row has
      const f = m[0].split(/ +/), nv = m[1] === 'F' ? 5 : 4, vals = f.slice(-nv).map(Number), a = f.slice(1, -nv);
      for (let c = 0; c < nv; c++) {
        const W = new Array(64).fill(0), C = []; let F;
        if (m[1] === 'F') { const s = +(a[1][0] === 'C'), g = +(a[1][1] === 'C'), b = +a[2][1], j = 12 + b, to = 24 + +a[3][1]; W[j] = a[0] === 'jr' ? R(15, 0, 0, 8) : beq(j, to); W[j + 1] = a[4] === 'lA' ? la(9, 1) : 0; W[to + c] = TM(3); C[3] = s; C[4] = +(s && b === 3); C[6] = C[7] = g; F = make(W, C, 8, to); }
        else if (m[1] === 'S') { const j = 12 + +a[1][1], to = j + +a[2][1]; W[j] = beq(j, to); W[j + 1] = a[3] === 'sA' ? I(SW, S0, 0, 0x44) : a[3] === 'lA' ? la(9, 1) : 0; W[to + c] = TM(3); C[3] = 1; C[4] = +(a[0] === 'C'); F = make(W, C, 7, to); }
        else { let q = 12 + +a[1][1]; const st = +(a[0] === 'C'), l6 = +(a[3] === 'l6'), tg = ['W', 'C', 'nx'].indexOf(a[4]), j = q + 1 + l6 + +a[2][1], to = tg === 2 ? j + 2 : 28; W[q++] = I(LW, S0, 15, 0x200); if (l6) W[q++] = la(14, 1); W[j] = R(15, 0, 0, 8); W[to + c] = TM(3); for (let l = 3; l < (tg === 2 ? 7 : 6); l++) C[l] = st; if (tg !== 2) C[7] = C[8] = tg; F = make(W, C, 9, to); }
        yield { key: [m[1], ...a, 'c' + c].join(' '), ...F, at: 1, v: vals[c] };
      }
    } return;
  }
  if (test === 'cold-w23') {
    const A = { '--': 0, T2: TM(11), IS: I(LHU, S2, 11, 0x70), DP: I(LW, S2, 11, 0xF0), T0: I(LHU, S2, 11, 0x100) }, C = { '--': 0, IS: I(LHU, S2, 9, 0x70), DP: I(LW, S2, 9, 0xF0), T0: I(LHU, S2, 9, 0x100), lA: I(LW, S0, 9, 0x84), SP: I(LHU, S2, 9, 0xDAE) }, D = { T2: TM(4), IS: I(LHU, S2, 10, 0x70) };
    const M = { '--': 0, sA: I(SW, S0, 0, 0x44), sB: I(SW, S3, 0, 0x44), lA: I(LW, S0, 8, 0x80), hA: I(LHU, S0, 8, 0x80), sT: I(SH, S2, 0, 0x108), sP: I(SW, S1, 0, 0x20), IS: I(LHU, S2, 8, 0x70) };
    for (const m of t.matchAll(/^W (\S\S) (\S\S) (\S\S) (\S\S) k(\d)((?: \d+){8})(?: \|((?: \d+)+))?$/gm)) { const v = m[6].trim().split(' ').map(Number), mid = m[7] ? m[7].trim().split(' ').map(Number) : null;
      for (let c = 0; c < 8; c++) { const F = lines(); F.line(0); F.line(0, TM(2), 0, R(2, 0, 4, 0x21)); F.line(0); for (let i = 0; i < +m[5]; i++) F.line(1); F.line(1, A[m[1]], M[m[2]], C[m[3]], D[m[4]]); for (let l = 0; l < 2; l++) { const w = [0, 0, 0, 0]; if (c >> 2 === l) w[c & 3] = TM(3); F.line(1, ...w); } F.line(1); F.line(0, I(SW, T9, 2, 0), I(SW, T9, 3, 4), I(SW, T9, 4, 8)); F.line(0, R(24, 0, 0, 8));
        const P = follow(F.code), k = P.filter((x) => x.t2).length, key = m[0].slice(0, 17) + ' c' + c; yield { key, cold: F.cold, P, at: k - 1, v: v[c] }; if (mid) yield { key: key + ' mid', cold: F.cold, P, at: k - 2, v: mid[mid.length === 1 ? 0 : c] }; } } return;
  }
  const B = blocksOf(test); if (!B.length) throw new Error('no blocks in ' + test); let id = -1, prev;
  for (const m of t.matchAll(/^[XY] (\w+) +c(\d) h(\w+) (\d+) (\d+)(?: - least \d+ \d+ -)? \|([ \d]*)(?:;.*|@\d+)?$/gm)) {
    if (m[1] !== prev) { prev = m[1]; id++; } const b = B[0].name ? B.find((x) => x.name === m[1]) : B[id], F = b.warm ? warmFrame(b.warm, +m[2]) : frame(b.L, +m[2]), key = `${m[1]} c${m[2]}`; check(F, parseInt(m[3], 16), test + ' ' + key);
    if (SKIP.on && b.text && SLOW.test(b.text)) continue;   // a read of the CD or ROM, or a store to the SPU: not in the rules
    if ((b.warm || b.L.flatMap((l) => l[1])).some(isCop)) continue;   // GTE and COP0: not in the rules
    const P = follow(F.code), reads = P.filter((x) => x.t2), own = m[6].trim().split(' ').filter(Boolean).map(Number), row = { cold: F.cold || null, P, id };
    yield { ...row, key: key + ' first', at: reads.length - 2, v: +m[4] }; yield { ...row, key: key + ' second', at: reads.length - 1, v: +m[5] };
    // the block's own timer reads: the first four, printed by register; a register read twice or stored by another load is left out
    own.forEach((v, i) => { const at = reads.findIndex((x, k) => k > 0 && k < reads.length - 2 && x.dst === OUT[i]); if (at > 0) row.P && (own[i] = { at, v }); });
    for (const o of own) if (typeof o === 'object') yield { ...row, key: key + ' own' + o.at, at: o.at, v: o.v };
  }
}
module.exports = { cells, item, root };
if (require.main === module) { const E = require('./engine.js'), { run } = require('./cputime.js'); for (const t of process.argv.slice(2)) { const p = E.logs(t).find((x) => /7001/.test(x)) || E.logs(t)[0], r = { log: path.basename(path.dirname(p)), n: 0, ok: 0, one: 0, lo: 0, hi: 0, none: 0 }; for (const c of cells(t, E.text(p))) { const o = run(c.P, (l) => !!(c.cold && c.cold[l])), e = c.v - (o[c.at] - o[0]); r.n++; if (e !== e) { r.none++; continue; } r.ok += e === 0; r.one += Math.abs(e) < 2; r.lo = Math.min(r.lo, e); r.hi = Math.max(r.hi, e); if (e && process.env.SHOW) console.log(c.key, e); } console.log(t, JSON.stringify(r)); } }
