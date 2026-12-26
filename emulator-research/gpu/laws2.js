'use strict';
// How long a lone triangle takes, as the page prints it. D = cycles from the last word's store to GPUSTAT bit 26, in the vertical blanking, fastest start. Nothing here is fitted at run time.
const C = require('./cost.js'), { rowsOf } = require('./tri.js'), L = require('./laws.js');
// every row a triangle walks, in order: from = the first pixel of the row before; r < l for a row without a pixel
function rowsAll(P){P=P.map(([x,y])=>({x,y}));let c=0;if(P[1].x<=P[0].x)c=P[2].x<=P[1].x?2:1;else if(P[2].x<P[0].x)c=2;const core=P[c],V=[...P],sw=(i,j)=>{const t=V[i];V[i]=V[j];V[j]=t};if(V[2].y<V[1].y)sw(1,2);if(V[1].y<V[0].y)sw(0,1);if(V[2].y<V[1].y)sw(1,2);const[A,B,D]=V;const at=(p,q,y)=>q.y===p.y?p.x:p.x+(q.x-p.x)*(y-p.y)/(q.y-p.y),row=y=>{const a=at(A,D,y),b=y<B.y?at(A,B,y):at(B,D,y);const l=Math.ceil(Math.min(a,b)-1e-9),r=Math.ceil(Math.max(a,b)-1e-9)-1;return[l,r]};
 const dn=(a,b)=>{const o=[];for(let y=a;y<b;y++)o.push(row(y));return o},up=(a,b)=>{const o=[];for(let y=a-1;y>=b;y--)o.push(row(y));return o};const parts=core===A?[dn(A.y,B.y),dn(B.y,D.y)]:core===B?[up(B.y,A.y),dn(B.y,D.y)]:[up(D.y,B.y),up(B.y,A.y)];const o=[];let prev=core.x;parts.forEach((part,i)=>{if(i&&core===B)prev=core.x;for(const[l,r]of part){o.push({from:prev,l,r,core:core.x});prev=l}});return o}
const pr = (a, b, c) => ((b - c) >> 1) - ((a - c) >> 1); // pairs of pixels from column a up to column b, counted from the leftmost vertex
const rectRows = (w, h) => Array.from({ length: h }, () => ({ from: 0, l: 0, r: w - 1, core: 0 }));
// new GPU, opaque: rows are made one after another (a pair a cycle flat, a pixel a cycle shaded, 2 cycles between rows); a writer behind them
function paint(R, px, t, v = 0) { // R: rowsAll
  const u = (x, r) => (px ? x - r.core : (x - r.core) >> 1); let free = -99, first = true;
  for (const r of R) {
    const n = r.r - r.l + 1; if (n <= 0) { t += 1 + Math.max(0, u(r.l, r) - u(r.from, r)); continue; } if (!first) t += 2 + v; first = false;
    const make = u(r.r + 1, r) - u(r.from, r), before = u(r.l, r) - u(r.from, r);
    for (let b = 0; b < n; b += 32) { const m = Math.min(32, n - b), end = b + m >= n; let ask = end ? t + make : t + before + (b + m) / (px ? 1 : 2); const late = free - 24 - ask; if (late > 0) { t += late; ask += late; } free = Math.max(ask, free) + (end ? 4 : 0) + Math.max(1, m >> 1) / 2; }
    t += make; }
  return Math.max(free - 2, t - 3) + v;
}
// new GPU, semi-transparent flat: every row 7 + p + 3.5 for each full 8 pairs
function semi(R) { let s = 0, p0 = null; for (const r of R) { if (!r) { s += 1; continue; } const p = pr(r.l, r.r + 1, r.core); p0 ??= p; s += 7 + p + 3.5 * (p >> 3); } return s + 7 + Math.min(7, p0 ?? 0); }
// does a triangle draw any row upwards? it does when its leftmost vertex is not the top one
const goesUp = (g) => { const P = g.pts.map(([x, y]) => ({ x, y })); let c = 0; if (P[1].x <= P[0].x) c = P[2].x <= P[1].x ? 2 : 1; else if (P[2].x < P[0].x) c = 2; return P[c].y > Math.min(...P.map((q) => q.y)); };
const NEW = {
  tri(g) { const R = g.R ??= rowsOf(g); return g.kind === 'semi' ? C.setup(g.pts) + semi(R) : g.kind === 'flat' ? C.setup(g.pts) + paint(rowsAll(g.pts), 0, 8.5 + (goesUp(g) ? 1.5 : 0)) : null; },
  after28(g) { const R = g.R ??= rowsOf(g); return g.kind === 'semi' ? semi(R) : paint(rowsAll(g.pts), g.kind === 'flat' ? 0 : 1, (g.kind === 'flat' ? 8.5 : 9) + (goesUp(g) ? 1.5 : 0)); }, // from bit 28 on, for the kinds whose set-up is a table
};
const OLD = {
  after28(g) { const R = g.R ??= rowsOf(g); let s = 0; for (const r of R) { if (!r) { s += 1; continue; } const n = r.r - r.l + 1, walk = g.kind === 'flat' || g.kind === 'semi' ? pr(r.from, r.l, r.core) : r.l - r.from, draw = g.kind === 'flat' ? pr(r.l, r.r + 1, r.core) : g.kind === 'semi' ? 3 * (((r.r - r.core) >> 1) - ((r.l - r.core) >> 1) + 1) - ((r.r - r.core) & 1 ? 0 : 1) : g.kind === 'sgour' ? 3 * n : n; s += Math.max(6, 1 + walk) + draw; } return s + (C.walk(g.pts).parts[0].length ? 4 : 0); },
};
module.exports = { rowsAll, goesUp, NEW, OLD, pr, rectRows, paint, semi };
if (require.main === module) for (const [nm, U, K] of [['NEW', C.NEW, NEW], ['OLD', C.OLD, OLD]]) for (const k of ['flat', 'gour', 'tex', 'semi', 'sgour']) {
  if (nm === 'NEW' && k === 'sgour') continue; const A = C.rows(U).filter((r) => r.g && r.g.fam === 'tri' && r.g.kind === k && !(k === 'tex' && /tex(15|8|4) .*(?!)/.test(r.l))).map((r) => ({ r, e: r.fast - r.s28 - K.after28(r.g) })).filter((x) => !(k === 'tex' && x.e > 150));
  if (process.argv[2] === 'up') { for (const u of [false, true]) { const h = {}; for (const x of A) if (goesUp(x.r.g) === u && x.r.fast < 2152) { const q = Math.round(x.e); h[q] = (h[q] || 0) + 1; } console.log(nm, k, u ? 'up' : 'down', JSON.stringify(h)); } }
  const s = A.filter((x) => x.r.fast < 2152), n = (d) => s.filter((x) => Math.abs(x.e) <= d).length, l = A.filter((x) => x.r.fast >= 2152);
  console.log(nm, k, 'under a line', s.length, '1:', n(1.01), '2:', n(2.01), '5:', n(5.01), 'range', Math.min(...s.map((x) => x.e)), Math.max(...s.map((x) => x.e)), '| longer', l.map((x) => (x.e / Math.floor(x.r.fast / 2152)).toFixed(0)).sort((a, b) => a - b).join(' '));
  console.log('   ', s.filter((x) => Math.abs(x.e) > 5).map((x) => x.r.n + ':' + x.r.l + ' ' + x.e.toFixed(0)).slice(0, 25).join(' | ')); }
