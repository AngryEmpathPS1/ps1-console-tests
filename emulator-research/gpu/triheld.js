'use strict';
// Seven tests of right triangles whose laws were made without them (their sources went public on 2026-12-25): D of bit 26 against finding 11's set-up and finding 74's rows.
// The words are stored a load apart, which is 5 cycles faster than back to back (finding 81).
const C = require('./cost.js'), T = require('./laws2.js');
const lg = (d) => (d ? 31 - Math.clz32(Math.abs(d)) : 0), bits = (d) => (d ? 32 - Math.clz32(Math.abs(d)) : 0);
// the set-up of every kind: a1, a2 = vertex 1's and 2's red (U without shading) less vertex 0's
const setupAll = (P, kind, a1 = 0, a2 = 0) => C.setup(P) + (kind === 'flat' || kind === 'semi' ? 0 : { gour: 129, tex: 85, gtex: 217 }[kind] + Math.max(2, lg(a1)) + bits(a2));
const up = (W, H) => [[W, 0], [0, H], [W, H]], dn = (W, H) => [[0, 0], [W, 0], [W, H]];
const law = (P, k) => { const kind = { f: 'flat', g: 'gour', t: 'tex' }[k]; return setupAll(P, kind, k === 'g' ? -64 : 0, k === 'g' ? -96 : 0) + T.NEW.after28({ kind, pts: P }) - 5; };
function rows(t) { // -> [{ k, P, d }]
  const o = []; let H = null; const test = /^gpu\/(gpu-tri-\w+)/m.exec(t)[1];
  for (const l of t.split('\n')) { const m = /^\s+(.*?)\s*:(.*)$/.exec(l); if (!m) continue; const cells = m[2].split('|').map((x) => x.trim()).filter((x) => x); if (!/^[fgt]t/.test(m[1])) { H = cells; continue; } if (!H || cells.length < H.length) continue;
    const k = m[1][0]; cells.slice(0, H.length).forEach((c, i) => { const d = +c.split(' ')[0]; if (!d) return; const h = H[i]; let P, q;
      if (test === 'gpu-tri-edges') { const [rl, rr] = h.split(',').map(Number), n = +/(\d+)$/.exec(m[1])[1]; P = [[rl * n, 0], [0, n], [(rl + rr) * n, n]]; }
      else if (test === 'gpu-tri-height') { if (/b$/.test(m[1])) return; P = up(+/(\d+)/.exec(m[1])[1], +h); if (+h === 0) return; }
      else if (test === 'gpu-tri-orient') { const [r, n] = h.split('x').map(Number); P = (/up/.test(m[1]) ? up : dn)(/ s$/.test(m[1]) ? r * n : r, n); }
      else if (test === 'gpu-tri-slope') { const n = +/(\d+)$/.exec(m[1])[1]; P = (/up/.test(m[1]) ? up : dn)(+h, n); }
      else if (test === 'gpu-tri-wide') P = up(+/(\d+)$/.exec(m[1])[1] * h, +h);
      else if (test === 'gpu-tri-long') P = up(+h, +/(\d+)$/.exec(m[1])[1]); else return;
      o.push({ test, k, P, d, e: d - law(P, k), l: m[1] + ' ' + h }); }); }
  return o; }
module.exports = { rows, setupAll, law, TESTS: ['edges', 'height', 'orient', 'slope', 'wide', 'long'].map((x) => 'gpu-tri-' + x) };
if (require.main === module) { const E = require('./engine.js'); for (const t of module.exports.TESTS) for (const k of 'fgt') { const seen = {}, a = []; for (const p of E.logs(t)) for (const r of rows(E.text(p))) if (r.k === k) { if (r.d < 2152) a.push(r.e); if (Math.abs(r.e) > 2 && r.d < 2152) seen[r.l] = r.e.toFixed(1); } if (a.length) console.log(t, k, a.length, 'within 1:', a.filter((x) => Math.abs(x) <= 1.01).length, '2:', a.filter((x) => Math.abs(x) <= 2.01).length, 'worst', Math.max(...a.map(Math.abs)).toFixed(1), JSON.stringify(seen).slice(0, 700)); } }
