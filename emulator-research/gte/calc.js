'use strict';
// Readers of the public logs for build.js and check.js: text of one log, recipe -> [{ v, line, src }].
const path = require('path'); const lazy = {}; const lib = (n) => (lazy[n] ??= require('./' + n)), cases = () => lib('cases.json');
const CALC = {}; const at = (L, i, v) => ({ v, line: i + 1, src: L[i].trim().slice(0, 160) });
const testOf = (p) => path.basename(p).replace(/\.txt$/, '').replace(/-(SCPH-\d+|runner|unirom).*$/, '').replace(/-again$/, '');
CALC.nlines = (t, r) => { const re = new RegExp(String(r.a[0]).replace(/^\/|\/$/g, "")); return [{ v: t.split('\n').filter((x) => re.test(x)).length }]; };
CALC.rows = (t, r) => { const a = new RegExp(r.a[0]), b = new RegExp(r.a[1]); const L = t.split('\n').filter((x) => a.test(x)); return L.length ? [{ v: L.filter((x) => b.test(x)).length }] : []; };
// lines that match a pattern and differ from the first SCPH-7001 log's at the same place
const REF = {}; const ref = (test) => (REF[test] ??= lib('engine.js').text(lib('engine.js').logs(test, { units: ['7001'] })[0]));
CALC.same = (t, r) => { const re = new RegExp(r.a[0]), pick = (x) => x.split('\n').map((s) => s.trim()).filter((s) => re.test(s)); const a = pick(ref(r.test)), b = pick(t); return [{ v: b.filter((x, i) => x !== a[i]).length + Math.max(0, a.length - b.length) }]; };

// ---- the values: fuzz-gte and gte-undef, 'G word time hash hash'; gtem.js computes the registers from the program's number
const progs = (t) => [...t.matchAll(/^G (\w+) (\d+) (\w+) (\w+)/gm)].map((m) => ({ w: parseInt(m[1], 16), t: +m[2], pre: parseInt(m[3], 16), post: parseInt(m[4], 16) }));
const M = {}; const model = (und, off) => (M[und + off] ??= (() => {
  const { G: K, gen, load, save, hash, FN, OFF } = lib('gtem.js'), o = []; if (off) OFF[off] = 1;
  for (let id = 0; id < (und ? 672 : 4096); id++) {
    const q = gen(id, und ? 1 : 0), g = new K(), f = q.w & 63; load(g, q); const pre = hash(save(g)); let post = null, fl = 0, ov = 0, zz = 0;
    if (FN.includes(f)) { const d0 = g.div.bind(g); g.div = () => { const F = g.F; zz += !(g.c[26] & 0xffff) && !g.d[19]; g.F &= ~0x20000; const v = d0(); if (!(g.F & 0x20000)) ov++; g.F |= F; return v; }; g.run(q.w); const s = save(g); post = hash(s); fl = s[63]; }
    o.push({ w: q.w, f, pre, post, fl, ov, zz });
  }
  if (off) delete OFF[off]; return o;
})());
// a = [what, command (hex) | 'all', rule left out]: ok, n, miss (programs after the command), pre, premiss (registers after loading), flag<bit> (programs with that FLAG bit, right ones only),
// hi (command bits 20-24 set), div (divisions that didn't overflow, right programs only)
CALC.val = (t, r) => {
  const P = progs(t), k = r.a[0], c = r.a[1] === undefined || r.a[1] === 'all' ? null : parseInt(r.a[1], 16), m = model(false, r.a[2] || ''); if (P.length !== 4096) throw Error('programs ' + P.length); let v = 0;
  P.forEach((p, i) => {
    const q = m[i]; if (q.w !== p.w) throw Error('program ' + i); if (k === 'pre') { v += q.pre === p.pre; return; } if (k === 'premiss') { v += q.pre !== p.pre; return; } if (q.post === null || (c !== null && q.f !== c)) return; const ok = q.post === p.post;
    if (k === 'ok') v += ok; else if (k === 'n') v++; else if (k === 'miss') v += !ok; else if (k === 'hi') v += ok && (q.w >>> 20 & 31) !== 0; else if (k === 'div') v += ok ? q.ov : 0; else if (k === 'zz') v += ok ? q.zz : 0; else if (k.startsWith('flag')) v += ok && (q.fl >>> +k.slice(4) & 1); else throw Error(k);
  });
  return [{ v }];
};
// the timer's reading of a command: a = [command], every program one value
CALC.vtime = (t, r) => { const c = parseInt(r.a[0], 16), L = t.split('\n'), o = []; L.forEach((l, i) => { const m = /^G (\w+) (\d+) /.exec(l); if (m && (parseInt(m[1], 16) & 63) === c) o.push(at(L, i, +m[2])); }); return o; };
// undefined codes: a = [what, codes | 'all', command]: diff (programs whose registers differ from the first SCPH-7001 log's), tdiff (whose time does), n, as (registers of that defined command)
CALC.und = (t, r) => {
  const P = progs(t), R = progs(ref(r.test)), k = r.a[0], c = r.a[1] === 'all' ? null : String(r.a[1]).split('+').map((x) => parseInt(x, 16)); const { G: K, gen, load, save, hash, FN } = lib('gtem.js'); let v = 0;
  P.forEach((p, i) => {
    const f = p.w & 63; if (FN.includes(f) || (c && !c.includes(f))) return;
    if (k === 'n') v++; else if (k === 'diff') v += p.post !== R[i].post; else if (k === 'tdiff') v += p.t !== R[i].t; else if (k === 'as') { const q = gen(i, r.test === 'gte-undef' ? 1 : 0), g = new K(); load(g, q); g.run((p.w & ~63) | parseInt(r.a[2], 16)); v += hash(save(g)) === p.post; } else if (k === 'as0') { const g = new K(); load(g, gen(i, r.test === 'gte-undef' ? 1 : 0)); g.run(parseInt(r.a[2], 16)); v += hash(save(g)) === p.post; } else throw Error(k);
  });
  return [{ v }];
};
// gte-undef prints the data registers after each program: how many programs of some codes leave all of some registers as they were loaded. a = [codes, registers]
CALC.kept = (t, r) => { const c = r.a[0].split('+').map((x) => parseInt(x, 16)), g = r.a[1].split('+').map(Number), { G: K, gen, load, save } = lib('gtem.js'), L = t.split('\n'); let id = 0, v = 0; L.forEach((l, i) => { const m = /^G (\w+)/.exec(l); if (!m) return; const q = gen(id++, 1); if (!c.includes(parseInt(m[1], 16) & 63)) return; const k = new K(); load(k, q); const o = save(k), D = L[i + 1].trim().split(' ').map((x) => parseInt(x, 16)).slice(-33); v += g.every((x) => (o[x] >>> 0) === D[x]); }); return [{ v }]; };
// gte-undef again, its 33 printed registers against another command with sf = 0 and lm = 0: programs of some codes that agree. a = [codes, command, registers that may differ (32 is FLAG)]
const undRows = (t) => { const L = t.split('\n'), R = []; let id = 0; L.forEach((l, i) => { const m = /^G (\w+)/.exec(l); if (m) R.push({ id: id++, w: parseInt(m[1], 16) >>> 0, D: L[i + 1].trim().split(' ').map((x) => parseInt(x, 16) >>> 0).slice(-33) }); }); return R; };
CALC.like = (t, r) => { const c = String(r.a[0]).split('+').map((x) => parseInt(x, 16)), no = r.a[2] === undefined ? [] : String(r.a[2]).split('+').map(Number), { G: K, gen, load, save } = lib('gtem.js'); let v = 0; for (const e of undRows(t)) { if (!c.includes(e.w & 63)) continue; const g = new K(); load(g, gen(e.id, 1)); g.run(parseInt(r.a[1], 16)); const o = save(g); o[32] = o[63]; v += e.D.every((x, i) => no.includes(i) || x === (o[i] >>> 0)); } return [{ v }]; };
// gte-undef's 04h (the last quotient 1FFFFh, S = RFC, both left by what this test does before) and 2Bh, 2Ch (one place of the ring for the whole log)
CALC.tail3b = (t) => { const { c04, same } = lib('undef.js'), { G: K, gen, load, save } = lib('gtem.js'), R = undRows(t).filter((e) => (e.w & 63) === 0x3b).map((e) => ({ e, p: gen(e.id, 1) })), Q = new Set([0x1ffff]);   // 3Bh: one quotient for the whole log, found from MAC0
  const on = (x, q) => { const g = new K(); load(g, x.p); if (q !== null) c04(g, q, g.c[21]); return g; }; for (const x of R) { const g = on(x, null), q = ((x.e.D[24] | 0) - (g.c[28] | 0)) / g.c[27]; if (Number.isInteger(q) && q >= 0 && q <= 0x1ffff) Q.add(q); }
  return [{ v: Math.max(...[...Q].map((q) => R.filter((x) => same(save(on(x, q)), x.e.D)).length)) }]; };
// the quotient that most of 3Bh's 16 programs in gte-undef were computed with (hexadecimal): 1 if it is a[0]; a = n: 1 for any log
CALC.q3b = (t, r) => { if (r.a[0] === 'n') return [{ v: 1 }]; const { gen } = lib('gtem.js'), R = undRows(t).filter((e) => (e.w & 63) === 0x3b), hit = (q) => R.filter((e) => { const c = gen(e.id, 1).c; return ((Math.imul(q, c[27]) + c[28]) | 0) === (e.D[24] | 0); }).length; return [{ v: +(hit(parseInt(r.a[0], 16)) > R.length / 2) }]; };
CALC.tail = (t, r) => { const c = parseInt(r.a[0], 16), { c04, c2b, same } = lib('undef.js'), { G: K, gen, load, save } = lib('gtem.js'), s = [0, 0, 0]; for (const e of undRows(t)) { if ((e.w & 63) !== c) continue; for (let p = 0; p < 3; p++) { const g = new K(); load(g, gen(e.id, 1)); if (c === 4) c04(g, 0x1ffff, g.c[21]); else c2b(g, c, e.w >> 19 & 1, e.w >> 10 & 1, p); s[p] += same(save(g), e.D); } } return [{ v: Math.max(...s) }]; };
// gte-undef2, 2b and 12: 'E id P F time registers'. a = [what, codes]: ok (rows the page's rule gives, all 32 registers and FLAG), n; for 2Bh and 2Ch with the ring's place that the whole log shares;
// 'other': rows that differ from the first SCPH-7001 log's, a[2] a register left out
const rowsE = (t) => [...t.matchAll(/^E (\d+) (\w+) (\w+) (\d+) (.*)$/gm)].map((m) => ({ id: +m[1], P: parseInt(m[2], 16), F: parseInt(m[3], 16), t: +m[4], v: m[5].trim().split(' ').map((x) => parseInt(x, 16)) })).filter((e) => e.v.length >= 33);
CALC.behind = (t, r) => {
  const c = String(r.a[1]).split('+').map((x) => parseInt(x, 16)), E = rowsE(t), { mk, c04, c2b, same } = lib('undef.js'), { G: K, load, save } = lib('gtem.js'), k = r.a[0]; if (!E.some((e) => c.includes(e.F & 63))) return [];
  if (k === 'other') { const by = {}; for (const e of rowsE(ref(r.test))) by[e.id] = e; const no = r.a[2] === undefined ? -1 : +r.a[2]; return [{ v: E.filter((e) => c.includes(e.F & 63) && by[e.id] && e.v.some((x, i) => i !== no && x !== by[e.id].v[i])).length }]; }
  let n = 0, ok = 0, last = 0x1ffff, turn = 0; const slot = [0, 0, 0];
  for (const e of E) {
    const f = e.F & 63, R = mk(Math.imul(0x85EBCA6B, e.id + 1)); R.n(); R.n(); const A = R.set(), B = R.set(), g = new K(); load(g, A); let div = null; const d0 = g.div.bind(g); g.div = () => (div = d0());
    if (r.test === 'gte-undef12') turn += e.P; else { g.run(e.P); if (div !== null) last = div; } if (!c.includes(f)) continue; n++; load(g, B);
    if (f === 0x2a) { g.run(e.F); ok += same(save(g), e.v); continue; } if (f === 4 || f === 0x3b) { c04(g, last, g.d[25]); ok += same(save(g), e.v); continue; }
    const d = [...g.d], x = [...g.c]; for (let s = 0; s < 3; s++) { g.d.set(d); g.c.set(x); c2b(g, f, e.F >> 19 & 1, e.F >> 10 & 1, (((s - turn) % 3) + 3) % 3); slot[s] += same(save(g), e.v); }
  }
  return [{ v: k === 'n' ? n : ok || Math.max(...slot) }];
};
// gte-undef2's early build (session gteundef2a-trunc) holds the first of the later codes too: ids from 800 on, the programs of gte-undef2b. n, or those that differ from gte-undef2b's first SCPH-7001 log in a register
CALC.late = (t, r) => { const by = {}; for (const e of rowsE(ref('gte-undef2b'))) by[e.id] = e; const L = rowsE(t).filter((e) => by[e.id] && (!r.a[1] || r.a[1].split('+').includes((e.F & 63).toString(16)))); return L.length ? [{ v: r.a[0] === 'n' ? L.length : L.filter((e) => e.v.some((x, i) => x !== by[e.id].v[i])).length }] : []; };
// gte-undef5: S behind a read of one of the queues, 'S set R hi lo hiY S': ok = rows of R in a[0] whose S has the upper half of the register's marker a[1]
CALC.queue = (t, r) => { const c = String(r.a[0]).split('+').map(Number); let v = 0; const top = {}; for (const m of t.matchAll(/^S (\d) (\d+) \d+ \w+ \d+ (\w+)/gm)) { if (!c.includes(+m[2])) continue; v += r.a[1] === 'n' ? 1 : r.a[1] === 'sy' ? [12, 13, 14, 15].some((j) => parseInt(m[3].slice(4), 16) === { 0: 0x140, 1: 0x1c0 }[m[1]] + j) : m[3].slice(0, 4) === { 0: '0' + (0x140 + +r.a[1]).toString(16), 1: '0' + (0x1c0 + +r.a[1]).toString(16) }[m[1]]; } return [{ v }]; };
// gte-undef3: 04h behind every function code; the quotient it used is (MAC0 - DQB) / DQA. a = [what, codes]. new: how many of the codes 04h finds with another quotient than before (told behind the same code or behind a documented one
// that doesn't divide, as that code ran once more with 07h in between); n: 04h's rows behind the codes; 1 or 30: those whose quotient is the one RTPS leaves on the code's registers, or RTPT for its last vertex
CALC.quot = (t, r) => { let q = null, was = -1; const S = new Set(), c = String(r.a[1] ?? '').split('+').map((x) => parseInt(x, 16)), { G: K, load } = lib('gtem.js'), { mk } = lib('undef.js'); let v = 0;
  for (const e of rowsE(t)) { const x = e.P & 63; if ((e.F & 63) !== 4) continue; const n = ((e.v[24] | 0) - ((0x11c << 16) | 0x5c)) / 0x5b; if (r.a[0] === 'out7') v += n === q && n !== 0x1ffff && n !== 0x5a;
    if ((was === x || (![1, 0x30].includes(was) && lib('gtem.js').FN.includes(was))) && n !== q && !lib('gtem.js').FN.includes(x) && x !== 0 && x !== 0x1a) S.add(x.toString(16)); q = n; was = x;
    if (r.a[0] === 'new' || r.a[0] === 'out7' || !c.includes(x)) continue; if (r.a[0] === 'n') { v++; continue; } const R = mk(Math.imul(0x27D4EB2F, e.id + 1)); R.n(); R.n(); const g = new K(); let last = null; load(g, R.set()); const d0 = g.div.bind(g); g.div = () => (last = d0()); g.run(parseInt(r.a[0], 16)); v += last === n; }
  return [{ v: r.a[0] === 'new' ? S.size : v, src: [...S].join() }]; };
// gte-undef on the SCPH-1000: programs of a code in which IR0 (a[0] = 8) or OTZ (7) is MAC0 SAR 12, limited (a[2] = f: or MAC0 was cut, FLAG bit 16 or 15); or (24) in which MAC0 differs from this console's first log
CALC.own0 = (t, r) => { const c = parseInt(r.a[1], 16), L = undRows(t).filter((e) => (e.w & 63) === c), M = undRows((REF.own0 ??= lib('engine.js').text(lib('engine.js').logs('gte-undef', { units: ['1000'] })[0]))).filter((e) => (e.w & 63) === c);
  return [{ v: L.filter((e, i) => r.a[0] == 24 ? e.D[24] !== M[i].D[24] : (r.a[2] === 'f' && (e.D[32] >>> 15 & 3) > 0) || e.D[r.a[0]] === Math.max(0, Math.min(r.a[0] == 8 ? 0x1000 : 0xffff, (e.D[24] | 0) >> 12))).length }]; };
// gte-undef4: which register 04h starts from after each read; how many of the 128 rows agree with the page's table (starts.js)
CALC.start = (t, r) => { const S = lib('starts.js'); let n = 0, ok = 0; for (const m of t.matchAll(/^E (\d+) (\d) (\d+) (\w+) (\d+) (.*)$/gm)) { const v = parseInt(m[6].split(' ')[14], 16) >>> 0, w = S.of(+m[3]), mark = w >= 32 ? 0x100 + w - 32 : 0x140 + w; n++; ok += v === ((mark << 16 | mark) >>> 0); } return [{ v: r.a[0] === 'n' ? n : ok }]; };

// ---- the time: gtetime.js against the logs. A rule left out: its name in gtetime.js; 'first' leaves out the three that came after the first scores
const PRED = {}, FIRST = ['CN', 'RG', 'GA'];
function withRules(off, f) { const { GT } = lib('gtetime.js'), keep = { ...GT }; for (const k of off === 'first' ? FIRST : off ? off.split('+') : []) if (k === 'RF') { GT.RF = 5; GT.RN = 5; } else if (k === 'RB') GT.RB = 1; else GT[k] = 0; try { return f(); } finally { for (const k in GT) delete GT[k]; Object.assign(GT, keep); } }
const pred = (key, off, f) => (PRED[key + '|' + off] ??= withRules(off, f));
const at0 = (P, cold) => { const o = lib('gtetime.js').run(P, cold); return o.map((x) => x - o[0]); };
function* pairs(test, t, off) {
  const { dep, ext, T2, N } = lib('pdep.js'), cold = /-c/.test(test), g = /ext/.test(test) ? ext : dep, cop = /ext/.test(test) ? [11, 12, 13] : [8, 9, 10, 11, 12, 13, 15]; let p; const no = (P, n) => { for (let i = 0; i < n; i++) P.push(N); };
  for (const L of t.split('\n')) {
    let m; if ((m = /^P (\d+) (\d+)/.exec(L))) { p = [+m[1], +m[2]]; continue; } if (!L.startsWith('A ') || !p.some((x) => cop.includes(x))) continue; const v = L.trim().split(' ').slice(1).map(Number);
    for (let c = 0; c < 7; c++) yield { v: v[2 + c], p: pred([test, p, v[0], v[1], c].join(), off, () => { const P = [T2(2)]; no(P, v[0]); P.push(g(p[0], 12)); no(P, v[1]); P.push(g(p[1], 13)); no(P, c); P.push(T2(3), N, { k: 'nop', src: [31] }, N); return at0(P, () => cold)[1]; }), key: p.join(' ') + ' a' + v[0] + ' b' + v[1] + ' c' + c };
  }
}
const words = (s) => s.split(' ').map((x) => parseInt(x, 16));
function* host(test, t, off, col) { const W = cases()[test], { prog } = lib('fzgrid.js'); for (const id in W) { const m = new RegExp('^c ' + id + ' (\\d+) (\\d+)', 'm').exec(t); if (!m) continue; yield { v: +m[col === 'cold' ? 1 : 2], p: pred([test, id, col].join(), off, () => at0(prog(words(W[id])), (l) => col === 'cold' && l >= 200)[1]), key: test + ' ' + id, id }; } }
function* blocks(test, t, off) { for (const c of lib('gblocks.js').cells(test, t)) yield { v: c.v, p: pred([test, c.id, !!c.cold, c.key].join(), off, () => at0(c.P, (l) => !!(c.cold && c.cold[l])))[c.at], key: c.key, id: c.id }; }
const cellsOf = (test, t, off, col) => (/^pair-/.test(test) ? pairs(test, t, off) : cases()[test] ? host(test, t, off, col) : blocks(test, t, off));
// a = [what, column (warm | cold), rules left out]: ok, n; err (every miss: console less rule); blocks, badblocks
CALC.score = (t, r, info) => {
  const test = testOf(info.p), k = r.a[0], a = [...cellsOf(test, t, r.a[2] || '', r.a[1] || 'warm')]; if (!a.length) throw Error('no cells in ' + info.p);
  if (k === 'n') return [{ v: a.length }]; if (k === 'ok') return [{ v: a.filter((c) => c.v === c.p).length }]; if (k === 'err') return a.filter((c) => c.v !== c.p).map((c) => ({ v: c.v - c.p }));
  if (k === 'blocks') return [{ v: new Set(a.map((c) => c.id)).size }]; if (k === 'badblocks') return [{ v: new Set(a.filter((c) => c.v !== c.p).map((c) => c.id)).size }]; throw Error(k);
};
// io-lwc2, io-lwc2b, lwc2-chain: on-chip stores, then lw (L, U with a reader behind it), lwc2 (G), sw (W) or a no-op (-) in a row, all RAM; the rows with an lwc2; then an on-chip load or a no-op; the least time of each cell. a = [n | ok, rules left out, rom: the rows with an lwc2 from the BIOS ROM (S) that have no store in front]
CALC.chain = (t, r) => { let v = 0; const N = { k: 'nop' }, X = { L: [{ k: 'ram', b64: 'R', dst: 12, src: [24, 12] }], G: [{ k: 'ram', b64: 'R', dst: 0, c2: 1, src: [24, 1] }], W: [{ k: 'st', blk: 'B', b64: 'R4', src: [24, 0] }] }; X.S = [{ k: 'rom', b64: 'Q', dst: 0, c2: 1, src: [24, 1] }]; X.U = [...X.L, { k: 'nop', src: [12, 0], w: 12 }];
  for (const m of t.matchAll(/^  X (\w+) R (\w+)\s+(k.*)$/gm)) { if (r.a[2] === 'rom' ? !m[1].includes('S') : /[RS]/.test(m[1]) || !m[1].includes('G')) continue; for (const g of m[3].matchAll(/k(\d) (\S+) (\S+) (\S+) (\S+)/g)) [3, 5, 8, 12].forEach((q, i) => { if (r.a[2] === 'rom' && +g[1]) return; if (r.a[0] === 'n') { v++; return; }
    const no = (n) => Array(n).fill(N), P = [{ k: 'io', t2: 1, dst: 6, b64: 'T', src: [25, 6] }, ...no(6 + q)]; for (let j = 0; j < +g[1]; j++) P.push({ k: 'sio', b64: 'IO', src: [25, 10] }); for (const x of m[1]) P.push(...(X[x] || [N])); P.push(m[2] === 'exp' ? { k: 'io', dst: 11, b64: 'IO', src: [25, 11] } : N, { k: 'io', t2: 1, dst: 7, b64: 'T', src: [25, 7] }, N, N);
    v += pred(['chain', m[1], m[2], g[1], q].join(), r.a[1] || '', () => at0(P, () => false)[1]) === parseInt(g[2 + i]); }); } return [{ v }]; };
// how long a command runs: the programs that hold it, scored with its length moved by a[2]. a = [n | ok, command, move]
const LC = {}; CALC.len = (t, r, info) => {
  const test = testOf(info.p), W = cases()[test], f = parseInt(r.a[1], 16), { GTE } = lib('gblocks.js'), { prog } = lib('fzgrid.js');
  const ids = Object.keys(W).filter((id) => words(W[id]).some((w) => w >>> 25 === 0x25 && (w & 63) === f)); if (!ids.length) return []; let v = 0;
  for (const id of ids) { const m = new RegExp('^c ' + id + ' (\\d+) (\\d+)', 'm').exec(t); if (!m) continue; for (const c of [0, 1]) { if (r.a[0] === 'n') { v++; continue; }
    const k = [test, id, c, f, r.a[2] || 0].join(); LC[k] ??= (() => { const n0 = GTE[f]; GTE[f] = n0 + (+r.a[2] || 0); try { return at0(prog(words(W[id])), (l) => c === 1 && l >= 200)[1]; } finally { GTE[f] = n0; } })(); v += +m[c ? 1 : 2] === LC[k]; } }
  return [{ v }];
};
module.exports = CALC; module.exports.cellsOf = cellsOf;
