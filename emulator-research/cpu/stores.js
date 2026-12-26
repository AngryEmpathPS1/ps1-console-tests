'use strict';
// Two to six stores and the reads behind them against cputime.js: ram-store-io2 to -io7 and gp0-store's row A. cells(test, text of a log, text of the test's main.cpp) -> { key, n: how many stores, v, P }
// The instructions are read out of the test's own source (its FN lines). ram-store-io5 to -io7 print sixteen runs a row: the commonest counts. The older three print only the fastest and the slowest: the fastest counts.
//   node stores.js        prints the scores
const N = { k: 'nop' }, BASE = { t6: 0, t7: 0x400, t5: 0x800, t4: 0x1000 }, NO = { t1: 9, t2: 10, t3: 11 };
const often = (a) => { const c = {}; for (const x of a) c[x] = (c[x] || 0) + 1; return +Object.entries(c).sort((x, y) => y[1] - x[1] || x[0] - y[0])[0][0]; };
function programs(src) {
  const out = {};
  for (const m of src.matchAll(/^FN\(f_(\w+),(.*)\)\s*$/gm)) { const P = [];
    const s = m[2].replace(/\bT1\b/, '"lhu $t1, 0x1120($t9)\\n"').replace(/\bT2\b/, '"lhu $t2, 0x1120($t9)\\n"');
    for (const p of s.matchAll(/"((?:[^"\\]|\\.)*)"|NOPS\((\d+)\)/g)) { if (p[2] !== undefined) { for (let i = 0; i < +p[2]; i++) P.push(N); continue; }
      for (const l of p[1].split('\\n')) { const w = /^\s*(\w+) \$(\w+), (\w+)\(\$(\w+)\)/.exec(l); if (!w) { if (l.trim()) throw new Error('not understood: ' + l); continue; }
        if (w[4] === 't9') P.push({ k: 'io', dst: NO[w[2]], src: [25, NO[w[2]]], b64: 'r' + (Number(w[3]) >> 6), ...(w[3] === '0x1120' ? { t2: 1 } : {}) });
        else { const a = BASE[w[4]] + Number(w[3]); if (Number.isNaN(a)) throw new Error('base ' + w[4]); P.push(w[1] === 'sw' ? { k: 'st', blk: a >> 10, b64: a >> 6, src: [0] } : { k: 'ram', b64: a >> 6, dst: NO[w[2]], src: [NO[w[2]]] }); } } }
    out[m[1]] = [...P, N, N, N]; }
  return out;
}
const T = (d) => ({ k: 'io', t2: 1, dst: d, b64: 'r68', src: [25, d] });
function* cells(test, t, src) {
  if (test === 'gp0-store') { for (const m of t.matchAll(/^ *A(\d+) +(\d+)\.\.(\d+)/gm)) yield { key: 'A' + m[1], n: +m[1], v: +m[2], P: [T(9), ...Array(+m[1]).fill({ k: 'sio', b64: 'r96', src: [25, 0] }), T(10), N, N, N] }; return; }
  const F = programs(src); for (const m of t.matchAll(/^\s+(\w+) +(\d+)\.\.(\d+)((?: +\d+){16})? *$/gm)) if (F[m[1]]) yield { key: m[1], n: F[m[1]].filter((x) => x.k === 'st').length, v: m[4] ? often(m[4].trim().split(/ +/)) : +m[2], P: F[m[1]] };
}
const TESTS = ['ram-store-io2', 'ram-store-io3', 'ram-store-io4', 'ram-store-io5', 'ram-store-io6', 'ram-store-io7', 'gp0-store'];
module.exports = { cells, TESTS };
if (require.main === module) { const E = require('./engine.js'), fs = require('fs'), path = require('path'), { run } = require(process.env.CT || './cputime.js');
  for (const t of TESTS) { const src = fs.readFileSync(path.join(E.ROOT, 'hwtests', t, 'main.cpp'), 'latin1'), R = {}; let logs = 0;
    for (const p of E.logs(t)) { logs++; for (const c of cells(t, E.text(p), src)) (R[c.key] ??= { ...c, all: [] }).all.push(c.v); }
    const S = {}; const bad = []; for (const c of Object.values(R)) { const v = often(c.all), o = run(c.P, undefined, 0, process.env.OFF || ''), e = v - (o[o.length - 1] - o[0]), k = c.n > 5 ? '6+' : '1-5'; (S[k] ??= [0, 0])[1]++; if (!e) S[k][0]++; else bad.push(c.key + ':' + v + (e > 0 ? '+' : '') + -e); }
    console.log(t, logs + ' logs', JSON.stringify(S), bad.slice(0, 12).join(' ')); } }
