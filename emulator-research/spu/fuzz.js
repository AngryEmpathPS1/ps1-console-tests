// hwtests/fuzz-spu's 512 programs (1,024 recorded voices) through voice.js, against what the consoles printed.
//   node fuzz.js            one line per public log: hashes that match
//   node fuzz.js ablate     the same on the SCPH-7001's log with one rule of voice.js changed at a time
// The programs are rebuilt from the test's own generator (hwtests/fuzz-spu/main.cpp): xorshift32 from 9E3779B9h * (id + 1), two draws thrown away.
// Free per boot: the onset (ring index 8 or 9) and c (0 to 511: the envelope counter less the ring index). A voice whose envelope waits longer than 512 samples also needs to know which
// turn of the ring it started in (0 to 63, one per id): that is searched, and those voices are counted apart.
const V = require('./voice.js');
function program(id) {
  let r = Math.imul(0x9E3779B9, id + 1) >>> 0; const rnd = () => { r ^= r << 13; r >>>= 0; r ^= r >>> 17; r ^= r << 5; r >>>= 0; return r; }; rnd(); rnd();
  const ram = new Uint8Array(0x2000), v = [];
  for (let k = 0; k < 4; k++) {
    const o = 0x1000 + k * 128, loopAt = rnd() % 8, mode = rnd() % 4;
    for (let b = 0; b < 8; b++) { const q = o + b * 16, f = rnd() % 5; ram[q] = (f << 4) | (mode === 0 ? rnd() % 13 : 4 + rnd() % 9); ram[q + 1] = (b === loopAt ? 4 : 0) | (b === 7 ? (rnd() & 1 ? 3 : 1) : 0); for (let i = 2; i < 16; i++) ram[q + i] = rnd() & 255; }
  }
  for (let k = 0; k < 4; k++) { let pitch = 0x400 + rnd() % 0x1C00; if (!(rnd() % 4)) pitch = rnd() & 0x3FFF; const a = rnd() & 0x7F00, b = rnd() & 0xFF, c = rnd() % 3 ? 0 : 0x8000; v.push({ pitch, adsr1: a | b | c, adsr2: rnd() & 0xFFFF, start: 0x1000 + k * 128 }); }
  return { ram, v, pmon: rnd() % 3 ? 0 : rnd() & 0x0A };
}
function hash(s) { let f = 0; while (f < 512 && !s[f]) f++; let h = 2166136261; for (let i = f; i < f + 400 && i < 512; i++) { h = Math.imul(h ^ (s[i] & 255), 16777619); h = Math.imul(h ^ ((s[i] >> 8) & 255), 16777619); } return [f, (h >>> 0).toString(16)]; }
function voice(P, k, onset, c) {
  const base = { ram: P.ram, onset, c, len: 512 }; let mod = null, mp = 1;
  if ((P.pmon >> k) & 1) { const m = V.run({ ...base, ...P.v[k - 1] }); mp = m.maxP; mod = (i) => (i < 0 ? 0 : m.ring[i]); }
  const q = V.run({ ...base, ...P.v[k], mod }); return { ...q, maxP: Math.max(q.maxP, mp), pm: !!mod };
}
const PR = []; const prog = (i) => PR[i] || (PR[i] = program(i));
function score(text, fix) { // fix: { onset, c } of the log under the full rule, for a run with one rule changed (fitting them anew under a wrong rule finds a wrong counter)
  const want = {}; for (const m of text.matchAll(/^S (\d+) (\d+) (\w+) (\d+) (\w+) (\w+)\r?$/gm)) { want[m[1] + '.1'] = [+m[2], m[3]]; want[m[1] + '.3'] = [+m[4], m[5]]; }
  const hit = (id, k, on, c) => { const q = voice(prog(id), k, on, c), [f, h] = hash(q.ring), w = want[id + '.' + k]; return { ok: f === w[0] && h === w[1], q }; };
  const ids = [...new Set(Object.keys(want).map((x) => +x.split('.')[0]))]; let best = null; const P0 = {}; for (const id of ids) for (const k of [1, 3]) (P0[voice(prog(id), k, 8, 0).maxP] ||= []).push([id, k]);
  if (fix) best = { on: fix.onset, c: fix.c }; else for (const on of [8, 9]) { let c = 0, n = 0; for (let P = 2; P <= 512; P *= 2) { const s = [c, c | (P >> 1)].map((x) => (P0[P] || []).filter(([i, k]) => hit(i, k, on, x).ok).length); if (s[1] > s[0]) c |= P >> 1; n += Math.max(...s); } if (!best || n > best.n) best = { n, on, c }; }
  const o = { onset: best.on, c: best.c, short: 0, shortOk: 0, long: 0, longOk: 0, silent: 0, pm: 0, cut: 0, bad: [], samples: 0 };
  for (const id of ids) {
    const late = [];
    for (const k of [1, 3]) {
      const { ok, q } = hit(id, k, o.onset, o.c); if (q.pm) o.pm++; if (q.cut >= 0) o.cut++; if (q.ring.every((x) => !x)) o.silent++; else o.samples += 400;
      if (q.maxP <= 512) { o.short++; if (ok) o.shortOk++; else o.bad.push(id + '.' + k); } else late.push(k);
    }
    if (late.length) { let b = 0; for (let t = 0; t < 64 && b < late.length; t++) b = Math.max(b, late.filter((k) => hit(id, k, o.onset, o.c + 512 * t).ok).length); o.long += late.length; o.longOk += b; if (b < late.length) o.bad.push(id + '.long'); }
  }
  return o;
}
const ABLATE = [
  ['interp', 'sum of >>15', 'interpolation: each product >> 15, then the sum (psx-spx)'], ['interp', 'exact', 'interpolation: the exact sum >> 15'], ['filter', '+32, >>6', 'filter: (p1*a + p2*b + 32) >> 6 (psx-spx)'], ['filter', '>>6', 'filter: (p1*a + p2*b) >> 6'],
  ['filter', 'two >>6', 'filter: each product >> 6, then the sum (DuckStation)'],
  ['slow', 'above 6000h', 'exponential increase slows above 6000h, not from it (psx-spx)'], ['decayEnd', 'at', 'decay also ends at exactly (S+1)*800h'], ['below', 'never', 'a decreasing level stops at 0, no negative sample (psx-spx)'],
  ['clip', 0x4000, 'the step is clipped to 4000h, not 3FFFh (psx-spx)'], ['modMask', -1, 'the modulator with its bit 0'], ['modLag', 1, "the modulator's sample one earlier"], ['end', 20, 'the end flag acts one source sample later'], ['end', 28, 'the voice ends when the newest sample leaves the end block (DuckStation)'], ['end', 18, 'the end flag acts one source sample earlier'], ['sh30', false, 'rate 79h rising from 6000h waits 32,768 samples (psx-spx)'],
];
// hwtests/fuzz-spu-ring: the same programs with every sample printed. Samples of both rings that are equal, and rows (rings) that are equal whole
function rings(text) { const s = score(text), o = { onset: s.onset, c: s.c, n: 0, same: 0, rings: 0, whole: 0, loud: 0, bad: [] }; const R = [...text.matchAll(/^S (\d+) .*\nR1 (.*)\nR3 (.*)$/gm)]; for (const m of R) for (const k of [1, 3]) { const w = m[k === 1 ? 2 : 3].trim().split(/\s+/).map((x) => (parseInt(x, 16) << 16) >> 16); const P = prog(+m[1]); let b = 0; const T = voice(P, k, s.onset, s.c).maxP > 512 ? 64 : 1; for (let t = 0; t < T && b < 512; t++) { const q = voice(P, k, s.onset, s.c + 512 * t).ring; let e = 0; for (let i = 0; i < 512; i++) if (q[i] === w[i]) e++; if (e > b) b = e; } o.n += 512; o.same += b; o.rings++; if (b === 512) o.whole++; else o.bad.push(m[1] + '.' + k + ':' + b); if (w.some((x) => x)) o.loud++; } return o; }
module.exports = { rings, program, hash, voice, score, ABLATE };
if (require.main === module) {
  const E = require('../engine.js').as('spu'); const logs = E.logs('fuzz-spu').filter((p) => /^S 511 /m.test(E.text(p)));
  if (process.argv[2] === 'ablate') { const t = E.text(logs.find((p) => E.unitOf(p) === '7001')), f0 = score(t), own = { onset: f0.onset, c: f0.c }; for (const [k, v, w] of ABLATE) { const was = V.R[k]; V.R[k] = v; const o = score(t, own); V.R[k] = was; console.log(String(o.shortOk + o.longOk).padStart(5), 'of 1024  ', w); } } else
    for (const p of logs) { const o = score(E.text(p)); console.log(E.unitOf(p).padEnd(8), 'onset', o.onset, 'c', String(o.c).padStart(3), 'waits <= 512:', o.shortOk + '/' + o.short, 'longer:', o.longOk + '/' + o.long, 'silent', o.silent, 'pmon', o.pm, 'cut', o.cut, 'samples', o.samples, o.bad.slice(0, 6).join(' '), p); }
}
