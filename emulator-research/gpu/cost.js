'use strict';
// What a lone primitive costs, from the public logs of the gpu-shape-time family (the blanking ones), and a model in a few numbers to compare it with.
// The model's numbers are fitted HERE on the tests in FIT and tried on the others. node cost.js [old] [list]
const E = require('./engine.js');
const ORD = [[0, 1, 2], [0, 2, 1], [1, 0, 2], [1, 2, 0], [2, 0, 1], [2, 1, 0]];
const SH = { TL: (w, h) => [[0, 0], [w, 0], [0, h]], BR: (w, h) => [[w, 0], [0, h], [w, h]], TR: (w, h) => [[0, 0], [w, 0], [w, h]], BL: (w, h) => [[0, 0], [0, h], [w, h]], TLu: (w, h) => [[0, h], [w, 0], [0, 0]], BLd: (w, h) => [[0, 0], [w, h], [0, h]] };
const NEW = new Set(['5000', '5501', '5501 #2', '1001 #2', '7001', '7501', '7501 #2', '7502', '9001', '9001 #2', '101']), OLD = new Set(['1000', '1001']);
const BLANK = [1, 2, 3, 4, 5, 6, 7, 8, 11, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 41, 42, 45, 49, 50, 54, 55]; // measured in the vertical blanking
const tname = (n) => 'gpu-shape-time' + (n === 1 ? '' : n);
function geom(l, n) { // label -> { fam, pts } or { fam, w, h }
  let m; l = l.trim();
  if ((m = /^flat kite(16|32)? K(\d+) o(\d)$/.exec(l))) return { fam: 'tri', kind: 'flat', pts: ORD[+m[3] - 1].map((i) => [[0, 0], [+(m[1] || 16), +m[2]], [0, 64]][i]) };
  if ((m = /^(?:sprite|spr15|spr8|spr4|opaq sprite) (?:[67][0-9A-D]h )?(\d+)x(\d+)$/.exec(l))) return { fam: 'rect', kind: 'sprite', w: +m[1], h: +m[2] };
  if ((m = /^(flat|semi|gour|sgour|semi gour|opaq gour|tex|opaq tex15|semi tex15|opaq tex4|opaq tex8|semi tex4|semi tex8) (TLu|BLd|TL|TR|BL|BR) (\d+)x(\d+)((?: @\d+| X\d+)?)(?: o(\d))?$/.exec(l))) {
    const w = +m[3], h = +m[4]; let p = SH[m[2]](w, h); if (m[6]) p = ORD[+m[6] - 1].map((i) => p[i]); let k = m[1]; if (k === 'opaq gour') k = 'gour'; if (k === 'semi gour') k = 'sgour'; if (/^opaq tex|^tex/.test(k)) k = 'tex'; if (/^semi tex/.test(k)) k = 'stex'; return { fam: 'tri', kind: k, pts: p }; }
  if (n === 6 && (m = /^(TL|TR|BR|BL|TLu|BLd) (\d+)x(\d+)$/.exec(l))) return { fam: 'tri', kind: 'flat', pts: SH[m[1]](+m[2], +m[3]) };
  if ((n === 5 || n === 18 || n === 19) && (m = /^(TLu|BLd|TL|TR|BL|BR) (\d+)x(\d+)(?: @\d+)?$/.exec(l))) return { fam: 'tri', kind: 'flat', pts: SH[m[1]](+m[2], +m[3]) };
  if ((m = /^tri (flat|semi|gour|semi gour|tex15|tex4) (\d+)(?:x(\d+))?$/.exec(l))) { const w = +m[2], h = +(m[3] || w); return { fam: 'tri', kind: { flat: 'flat', semi: 'semi', gour: 'gour', 'semi gour': 'sgour', tex15: 'tex', tex4: 'tex' }[m[1]], pts: SH.TL(w, h) }; }
  if ((m = /^flat (TL|BR) (\d+)$/.exec(l))) return { fam: 'tri', kind: 'flat', pts: SH[m[1]](+m[2], +m[2]) };
  if ((m = /^(flat|semi) (?:[67][0-9A]h )?(\d+)x(\d+)(?: @\d+)?$/.exec(l)) && !/^(5|18|19)$/.test(String(n))) return { fam: 'rect', kind: m[1], w: +m[2], h: +m[3] };
  if ((m = /^(?:rect|tex) (\d+)x(\d+)(?: @\d+)?$/.exec(l))) return { fam: 'rect', kind: /^tex/.test(l) ? 'sprite' : 'flat', w: +m[1], h: +m[2] };
  if ((m = /^(fill|copy) (\d+)x(\d+)$/.exec(l))) return { fam: m[1], kind: m[1], w: +m[2], h: +m[3] };
  if ((m = /^(gour |semi )?(-?\d+),(-?\d+)$/.exec(l)) && n === 11) return { fam: 'line', kind: (m[1] || 'flat').trim(), dx: +m[2], dy: +m[3] };
  if ((m = /^line (gour )?(level|diag|steep)? ?(\d+)$/.exec(l))) return { fam: 'line0', kind: 'x' };
  return null;
}
function rows(want) { const out = [];
  for (const n of BLANK) { const by = {};
    for (const p of E.logs(tname(n))) { const u = E.unitOf(p); if (!want.has(u) || /slowvram/.test(p)) continue; const seen = {};
      for (const m of E.text(p).matchAll(/^(\S.*?)\s+(miss )?(\d+)\.\.(\d+)\s+(\d+)\.\.(\d+)\s*$/gm)) { const l = m[1].trim(); if (m[2] || seen[l] || +m[3] >= 7990) continue; seen[l] = 1; ((by[l] ??= {})[u] ??= []).push([+m[3], +m[4], +m[5], +m[6]]); } }
    for (const l in by) { const g = geom(l, n), all = Object.values(by[l]).flat(); out.push({ n, l, g, fast: E.S.median(all.map((x) => x[0])), lo: Math.min(...all.map((x) => x[0])), hi: Math.max(...all.map((x) => x[0])), slow: E.S.median(all.map((x) => x[1])), s28: E.S.median(all.map((x) => x[2])), units: Object.keys(by[l]).length, logs: all.length }); } }
  return out; }
// ---- the rows of a triangle in drawing order: from the leftmost vertex outwards; [first pixel, last pixel] or null for a row without a pixel
function walk(P) {
  P = P.map(([x, y]) => ({ x, y })); let c = 0; if (P[1].x <= P[0].x) c = P[2].x <= P[1].x ? 2 : 1; else if (P[2].x < P[0].x) c = 2; const core = P[c], V = [...P], sw = (i, j) => { const t = V[i]; V[i] = V[j]; V[j] = t; };
  if (V[2].y < V[1].y) sw(1, 2); if (V[1].y < V[0].y) sw(0, 1); if (V[2].y < V[1].y) sw(1, 2); const [A, B, C] = V;
  const at = (p, q, y) => (q.y === p.y ? p.x : p.x + ((q.x - p.x) * (y - p.y)) / (q.y - p.y)), row = (y) => { const a = at(A, C, y), b = y < B.y ? at(A, B, y) : at(B, C, y); const l = Math.ceil(Math.min(a, b) - 1e-9), r = Math.ceil(Math.max(a, b) - 1e-9) - 1; return r >= l ? [l, r] : null; };
  const down = (a, b) => { const o = []; for (let y = a; y < b; y++) o.push(row(y)); return o; }, up = (a, b) => { const o = []; for (let y = a - 1; y >= b; y--) o.push(row(y)); return o; };
  const parts = core === A ? [down(A.y, B.y), down(B.y, C.y)] : core === B ? [up(B.y, A.y), down(B.y, C.y)] : [up(C.y, B.y), up(B.y, A.y)];
  return { core: core.x, parts, split: core === B };
}
// pixel pairs of a row, counted from the core vertex's x; walk: from the row before's first pixel
function pairs(P, walks) { const w = walk(P), o = []; let empty = 0; let prev = w.core; w.parts.forEach((part, i) => { if (i && w.split) prev = w.core; for (const r of part) { if (!r) { empty++; continue; } const from = walks ? prev : r[0]; o.push([((r[1] + 1 - w.core) >> 1) - ((from - w.core) >> 1), r[1] - r[0] + 1 + (walks ? r[0] - prev : 0)]); prev = r[0]; } }); return { rows: o, empty }; }
const setup = (P) => { const lg = (d) => (d ? Math.floor(Math.log2(Math.abs(d))) : 0), dx = P[1][0] - P[0][0], dy = P[1][1] - P[0][1]; return 24 + Math.max(2, lg(dx)) + lg(dy); };
module.exports = { rows, walk, pairs, setup, geom, NEW, OLD, SH };
if (require.main === module) {
  const old = process.argv.includes('old'), R = rows(old ? OLD : NEW); const un = R.filter((r) => !r.g).map((r) => r.n + ':' + r.l); console.log(R.length, 'rows', un.length, 'not read'); if (process.argv.includes('list')) console.log(un.join(' | '));
  const c = {}; for (const r of R) if (r.g) { const k = r.g.fam + ' ' + r.g.kind; c[k] = (c[k] || 0) + 1; } console.log(c); const wide = R.filter((r) => r.hi - r.lo > 6); console.log('rows whose fastest differs by more than 6 cycles between logs:', wide.length, wide.slice(0, 12).map((r) => r.n + ':' + r.l + ' ' + r.lo + '-' + r.hi).join(' | '));
}
