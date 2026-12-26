'use strict';
// uncached code: cycles between the two Timer 2 reads of a pair program, from the page's rule
const COST = { nop: 0, st: 5, sio: 0, spad: 0, spadw: 0, ram: 4, io: 0, spu: 15, mul: 0, mf: 0 }, STEP = { ram: 1, io: 2, spu: 2 };
const time = (P) => { let t = 6 * (P.length - 1); for (let i = 1; i < P.length - 1; i++) t += COST[P[i].k];
  let paired = false; for (let i = 0; i < P.length - 1; i++) { const a = P[i], b = P[i + 1], mem = !['nop', 'mul', 'mf'].includes(b.k); if (STEP[a.k] && mem) t += STEP[a.k]; paired = a.k === 'st' && b.k === 'st' && a.blk === b.blk && !paired; if (paired) t -= 3; }
  return t; };
module.exports = { time };
if (require.main === module) {
  const E = require('./engine.js'), { G, prog } = require('./grid.js'); let p, n = 0, ok = 0; const D = {};
  for (const L of E.text(E.logs('pair-unc').find((q) => /7001/.test(q))).split('\n')) { let m; if ((m = /^P (\d+) (\d+)/.exec(L))) { p = [+m[1], +m[2]]; continue; } if (!/^A /.test(L)) continue; const v = L.trim().split(/\s+/).slice(1).map(Number);
    for (let c = 0; c < 7; c++) { const P = prog(G['pair-warm'][0], p[0], p[1], v[0], v[1], c).slice(0, -3), e = v[2 + c] - time(P); n++; if (!e) ok++; else (D[p] ??= new Set()).add(e); } }
  console.log('pair-unc', ok, 'of', n); console.log(Object.entries(D).slice(0, 10).map(([k, s]) => k + ': ' + [...s]).join('\n'));
}
