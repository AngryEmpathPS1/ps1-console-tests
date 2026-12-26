'use strict';
// Findings D42 and D44 as one program, written from their sentences: which channel's block comes when, and when a Timer 2 read comes back that is sent K cycles behind the DPCR store. node bus.js scores it on dma-tie24p, dma-tie6 and mdec-dma01.
//   run({ ch: { number: { w, n } }, prio: { number: 0..7 }, last: [the channel served longest ago ... the last one], enables }) -> blocks in order: { c, w, at (its start, counted from the first block's), E (a held read comes back), held (places of K that are held) }
// Channels: 0 and 1 (the MDEC takes and gives at once), 2 (the GPU takes at once), 4 (the SPU's bus: a 16-word block holds the bus for 137 cycles), 6 (OTC: one block; 256 words hold a refresh in the test, 10 more).
function run({ ch, prio, last, enables = 0 }) {
  const left = {}, seen = {}, out = []; for (const c in ch) { left[c] = ch[c].n; seen[c] = last.indexOf(+c); }
  const all = Object.keys(ch).map(Number), waiting = (c) => left[c] > 0, better = (a, b) => prio[a] - prio[b] || seen[a] - seen[b]; let clock = 100, prev = null, at = 0, E = 0;
  for (;;) {
    let ask = all.filter(waiting); if (!ask.length) break; const others = ask.length > 1;
    if ((prev === 2 || prev === 4) && others) ask = ask.filter((c) => c !== prev); // DMA2 and DMA4 don't ask right behind their own block
    const c = ask.sort(better)[0], w = ch[c].w, plus = c === 6 && w >= 256 ? 10 : 0;
    if (prev === null) E = 23 + enables + w + plus; else { const p = out[out.length - 1]; at += p.c === 4 ? 137 : p.w + (p.c !== c ? 7 : c === 2 ? 11 : 8); E += w + (p.c === c && !others ? 8 : 7) + plus; }
    out.push({ c, w: w + plus, at, E, held: w + plus }); left[c]--; seen[c] = clock++; prev = c;
  }
  // an OTC and two others with three different numbers, all asking at the start: the first two blocks run together
  if (all.length === 3 && all.includes(6) && new Set(all.map((c) => prio[c])).size === 3) { const [a, b, ...rest] = out; return [{ c: a.c, with: b.c, at: 0, E: a.E + b.w + 5, held: a.w + b.w + 5 }, ...rest.map((r) => ({ ...r, E: r.E - 2 }))]; }
  return out;
}
const read = (blocks, k) => { for (const b of blocks) if (k >= b.E - b.held - 21 && k <= b.E - 16) return b.E; return k + 16; };
// a printed grid: "K:T" where the step of T changes, over the list of K that the test tries
function grid(row, ks) { const P = new Map([...row.matchAll(/(\d+):(\d+)/g)].map((m) => [+m[1], +m[2]])), T = []; let cur = null, step = 0; for (const k of ks) { if (P.has(k)) { const v = P.get(k); step = cur === null ? 0 : v - cur; cur = v; } else cur += step; T.push(cur); } return T; }
const same = (blocks, row, ks) => grid(row, ks).every((t, i) => t === read(blocks, ks[i]));
const P7 = { '0>1': { 0: 0, 1: 7 }, '1>0': { 0: 7, 1: 0 }, eq: { 0: 3, 1: 3 } };
// score(test, text) -> { kind: [right, rows] }
function score(test, t) {
  const r = {}, add = (k, ok) => { const q = (r[k] ??= [0, 0]); q[1]++; q[0] += ok ? 1 : 0; }; let m;
  for (const l of t.split('\n')) {
    // mdec-dma01: at equal numbers the log doesn't say who was served last, so either may go first
    if (test === 'mdec-dma01' && (m = /^G (tab|in|out|both) (\w) (0>1|1>0|eq) bs (\d+)\/(\d+) T: (.*)$/.exec(l))) { const ch = {}; if (m[1] !== 'out') ch[0] = { w: +m[4], n: 32 / m[4] }; if (m[1] === 'out' || m[1] === 'both') ch[1] = { w: +m[5], n: 1 }; const ks = [...Array(128).keys()]; add('T', (m[3] === 'eq' ? [[0, 1], [1, 0]] : [[0, 1]]).some((last) => same(run({ ch, prio: P7[m[3]], last, enables: m[2] === 'M' ? 1 : 0 }), m[6], ks))); }
    if (test === 'dma-tie6' && (m = /^([GW]) (\d)(\d) pr (\S+) last (\d) N (\d+)( T)?: (.*)$/.exec(l))) { const a = +m[2], b = +m[3], N = +m[6], ch = { [a]: { w: 32, n: 1 }, [b]: { w: 32, n: 1 } }, prio = { 6: 0, [a]: m[4] === 'eq' ? 3 : m[4] === 'a>b' ? 2 : 5, [b]: m[4] === 'eq' ? 3 : m[4] === 'a>b' ? 5 : 2 }; if (N) ch[6] = { w: N, n: 1 };
      const o = run({ ch, prio, last: [+m[5] === a ? b : a, +m[5], 6] }); if (m[1] === 'W') { const f = o.flatMap((x) => [x.c, x.with]).find((c) => c === a || c === b); add('W', m[8][0] === (f === a ? 'a' : 'b')); } else if (m[7]) { const ks = []; for (let k = 0; k <= N + 100; k += k + 16 <= N - 12 ? 16 : 1) ks.push(k); add(N && m[4] !== 'eq' ? 'joined' : 'single', same(o, m[8], ks)); } }
    if (test === 'dma-tie24p' && (m = /^P \d (\S) (\d) (\d) (\d) \d+ : (\d+) (\d+)/.exec(l))) { const eq = !/[24]/.test(m[1]), o = run({ ch: { 2: { w: 16, n: +m[3] }, 4: { w: 16, n: +m[4] } }, prio: eq ? { 2: 3, 4: 3 } : m[1] === '2' ? { 2: 1, 4: 5 } : { 2: 5, 4: 1 }, last: [6 - m[2], +m[2]] });
      // printed: 4 + the start of the channel's last block; up to a refresh (10) later. DMA4's second block waits for the SPU: not in the program
      const at = (c) => 4 + o.filter((x) => x.c === c).pop().at, near = (got, want) => got - want >= 0 && got - want <= 10; add(m[3] + ' ' + m[4], near(+m[5], at(2)) && (m[4] === '2' || near(+m[6], at(4)))); }
  }
  return r;
}
module.exports = { run, read, score };
if (require.main === module) { const E = require('./engine.js'); for (const t of ['dma-tie24p', 'dma-tie6', 'mdec-dma01']) for (const p of E.logs(t)) console.log(t.padEnd(11), E.unitOf(p).padEnd(6), Object.entries(score(t, E.text(p))).map(([k, [a, b]]) => k + ': ' + a + '/' + b).join(', ')); }
