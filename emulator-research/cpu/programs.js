'use strict';
// The programs of the timing tests, as cputime.js wants them, with what a log says about each: cells(test) -> [{ P, cold, at: which marked read, pick: (log text) -> value }] in the log's order
const { gen, exec } = require('./fuzzcpu.js');
const T2 = (d) => ({ k: 'io', t2: 1, dst: d, b64: 'T', src: [d] }), N = { k: 'nop' };
const st = (b, r) => ({ k: 'st', blk: b >> 10, b64: b >> 6, src: [r] }), ld = (b, r) => ({ k: 'ram', b64: b >> 6, dst: r, src: [r] }), io = (b, r) => ({ k: 'io', b64: b, dst: r, src: [r] }), spu = (r) => ({ k: 'spu', b64: 'S', dst: r, src: [r] });
const MUL = (lat) => ({ k: 'mul', src: [8, 9], lat }), MF = { k: 'mf', w: 13, src: [] };
const warm = (k, r) => [N, st(0x40, 8), st(0x44, 8), st(0x440, 8), st(0x8040, 8), st(0x40, 8), { k: 'spad', sps: 1, src: [8] }, { k: 'sio', b64: 'T', src: [] }, ld(0x80, r), ld(0x8080, r), ld(0x81, r), { k: 'spad', dst: r, src: [r] }, io('I', r), spu(r), MUL(7), MF][k];
const ext = (k, r) => [N, ld(0x82, r), ld(0x83, r), st(0x42, 8), ld(0x81, r), ld(0x81, r), st(0x41, 8), st(0x41, 8), MUL(37), MF, { k: 'mt', src: [8] }, null, null, null, { k: 'mt', src: [8] }, { k: 'spad', dst: r, src: [r] }][k];
const dep = (k) => [N, { k: 'nop', src: [12, 12], w: 13 }, ld(0x80, 12), io('I', 12), spu(12), { k: 'spad', dst: 12, src: [12] }, st(0x40, 12), MUL(7)][k];
const GRID = { 'pair-warm': [warm, 0], 'pair-cold': [warm, 1], 'pair-ext': [ext, 0], 'pair-cext': [ext, 1], 'pair-dep': [dep, 0], 'pair-cdep': [dep, 1], 'pair-unc': [warm, 2] };
const reps = (P, k) => { for (let i = 0; i < k; i++) P.push(N); };
const ints = (L) => L.trim().split(/[\s/]+/).slice(1).map(Number);
// blocks of lines 'P x y [z]' and 'A a b ..' -> [block, numbers]
function* rows(t, head) { let p; for (const L of t.split('\n')) { if (L.startsWith(head + ' ') && /^. [\d ]+$/.test(L.trim())) { p = ints(L); continue; } if (p && /^A [\d /]+$/.test(L.trim())) yield [p, ints(L), L]; } }
const isCop = (g, p) => g === ext && [p[0], p[1]].some((k) => k >= 11 && k <= 13) || (g === dep && [p[0], p[1]].some((k) => k > 7));
function* cells(test, t) {
  if (GRID[test]) { const [g, c] = GRID[test]; for (const [p, v] of rows(t, 'P')) { if (isCop(g, p)) continue; for (let k = 0; k < 7; k++) { const P = [T2(2)]; reps(P, v[0]); P.push(g(p[0], 12)); reps(P, v[1]); P.push(g(p[1], 13)); reps(P, k); P.push(T2(3)); if (c < 2) P.push(N, { k: 'nop', src: [31] }, N); yield { key: [p, v[0], v[1], k].join(), P, cold: c, v: v[2 + k], what: p.join(' ') }; } } return; }
  if (test === 'tri-cold') { const K = (k, r) => [N, st(0x40, 8), ld(0x80, r), io('I', r)][k]; for (const [p, v] of rows(t, 'P')) for (let c = 0; c < 7; c++) { const P = [T2(2)]; reps(P, v[0]); P.push(K(p[0], 12)); reps(P, v[1]); P.push(K(p[1], 13)); reps(P, v[2]); P.push(K(p[2], 14)); reps(P, c + 1); P.push(T2(3), N, N, N); yield { key: [p, v.slice(0, 3), c].join(), P, cold: 1, v: v[3 + c] }; } return; }
  if (test === 'pair-mid') { const K = (k, r) => [N, st(0x40, 8), st(0x8040, 8), ld(0x80, r), ld(0x8080, r), io('I', r), spu(r)][k]; for (const [p, v] of rows(t, 'P')) for (let d = 0; d < 7; d++) { const P = [T2(2)]; reps(P, v[0]); P.push(K(p[0], 12)); reps(P, v[1]); P.push(K(p[1], 13)); reps(P, v[2]); P.push(T2(11)); reps(P, d); P.push(T2(3), N, N, N); const key = [p, v.slice(0, 3), d].join(); yield { key: key + 'm', P, cold: 1, at: 1, v: v[3 + 2 * d] }; yield { key: key + 'e', P, cold: 1, at: 2, v: v[4 + 2 * d] }; } return; }
  if (test === 'loop-cold') { const X = [N, ld(0x80, 12), ld(0x80, 12), io('I', 12), spu(12), st(0x40, 8), { k: 'spad', sps: 1, src: [8] }];
    for (const [p, v] of rows(t, 'L')) for (let c = 0; c < 4; c++) { const P = [{ ...T2(2), a: 0 }], top = 1 + v[0], nop = (a) => ({ ...N, a }); for (let i = 0; i < v[0]; i++) P.push(nop(1 + i)); for (let r = 0; r < p[1]; r++) P.push(nop(top), nop(top + 1), { ...X[p[0]], a: top + 2 }, r < p[1] - 1 ? { ...nop(top + 3), jmp: 1 } : nop(top + 3), nop(top + 4)); let a = top + 5; for (let i = 0; i < c; i++) P.push(nop(a++)); P.push({ ...T2(3), a: a++ }, nop(a++), nop(a++), nop(a++)); yield { key: [p, v[0], c].join(), P, cold: 1, v: v[1 + c], turns: p[1] }; } return; }
  const { kinds, PRE, POST, cprog } = require('./fuzzkinds.js'); const w = [];
  if (test === 'fuzz-cpu') for (const m of t.matchAll(/^P (\d+) (\d+) (\d+) (\d+) (\d+)/gm)) w.push([+m[1], 16, [+m[4]], [+m[2]]]); else for (const m of t.matchAll(/^T (\d+) ([\d ]+) \| ([\d ]+)/gm)) w.push([+m[1], -1, m[2].trim().split(' ').map(Number), m[3].trim().split(' ').map(Number)]);
  for (const [id, n, h, c] of w) { const G = gen(id), K = kinds(G, exec(G)); for (let i = 0; i < h.length; i++) { const Q = K.slice(0, n < 0 ? i : n); yield { key: id + '.' + i, id, P: [...PRE, ...Q, ...POST], cold: 0, v: h[i] }; yield { key: id + '.' + i + 'c', id, P: cprog(Q), cold: 1, v: c[i] }; } }
}
// what the rules say about a cell
const { run } = require('./cputime.js'), { time } = require('./unctime.js'), MEMO = new Map();
const VAR = { nofield: (P) => P.map((x) => (['ram', 'io', 'spu', 'spad'].includes(x.k) ? { ...x, src: [] } : x)), nowriter: (P) => P.map((x) => ({ ...x, w: undefined })) };
const says = (test, c, variant = '') => { const key = test + c.key + variant; if (!MEMO.has(key)) { const P = variant ? VAR[variant](c.P) : c.P; if (c.cold === 2) MEMO.set(key, time(P)); else { const o = run(P, () => !!c.cold); MEMO.set(key, o[c.at || 1] - o[0]); } } return MEMO.get(key); };
module.exports = { cells, says, rows, GRID };
if (require.main === module) { const E = require('./engine.js'); for (const t of process.argv.slice(2)) { const R = {}; for (const c of cells(t, E.text(E.logs(t).find((p) => /7001/.test(p))))) { const r = (R[c.cold] ??= { n: 0, ok: 0, one: 0, lo: 0, hi: 0 }), e = c.v - says(t, c); r.n++; r.ok += e === 0; if (e !== e) { r.none = (r.none || 0) + 1; continue; } r.one += Math.abs(e) < 2; r.lo = Math.min(r.lo, e); r.hi = Math.max(r.hi, e); } console.log(t, JSON.stringify(R)); } }
