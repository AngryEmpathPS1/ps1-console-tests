'use strict';
// Findings M45 and M44 programmed again from the page's sentences alone, without a look at mdec.js or color.js: are they enough? `node textrules.js` puts this in the others' place and scores every test with decoded.js.
// The random pictures of fuzz-mdec too (their first and last log). The tables and the zigzag order are psx-spx's.
const F = Math.floor, sg = (v, n) => { v = ((v % 2 ** n) + 2 ** n) % 2 ** n; return v >= 2 ** (n - 1) ? v - 2 ** n : v; }, lim = (v, a, b) => (v < a ? a : v > b ? b : v);
const zigzag = [0, 1, 5, 6, 14, 15, 27, 28, 2, 4, 7, 13, 16, 26, 29, 42, 3, 8, 12, 17, 25, 30, 41, 43, 9, 11, 18, 24, 31, 40, 44, 53, 10, 19, 23, 32, 39, 45, 52, 54, 20, 22, 33, 38, 46, 51, 55, 60, 21, 34, 37, 47, 50, 56, 59, 61, 35, 36, 48, 49, 57, 58, 62, 63];
const zagzig = []; zigzag.forEach((k, pos) => { zagzig[k] = pos; });
function block(hw, i, qt) {
  while (i < hw.length && hw[i] === 0xfe00) i++;
  const q = hw[i] >> 10, value = [], step = (level, k, first) => (q === 0 ? level * 4 : first ? level * 2 * qt[0] : F(level * q * qt[k] / 4)); let k = 0; value[0] = step(sg(hw[i], 10), 0, true); i++;
  while (i < hw.length) { const n = hw[i]; if (n === 0xfe00) { i++; break; } k += 1 + (n >> 10); if (k > 63) break; value[k] = step(sg(n, 10), k, false); i++; if (k === 63) break; }
  const c = Array(64).fill(0); value.forEach((v, kk) => { v = lim(v, -0x800, 0x7ff); if (q !== 0 && v !== 0 && v % 2 === 0) v += v > 0 ? -1 : 1; c[q === 0 ? kk : zagzig[kk]] = v * 8; });
  return { c, next: i };
}
function idct(c, st) { const t = [], s = [];
  for (let x = 0; x < 8; x++) for (let y = 0; y < 8; y++) { let sum = 0; for (let z = 0; z < 8; z++) sum += F(c[y + z * 8] * F(st[x + z * 8] / 8) / 0x400); t[x + y * 8] = sg(F(sum / 0x10), 13); }
  for (let x = 0; x < 8; x++) for (let y = 0; y < 8; y++) { let sum = 0; for (let z = 0; z < 8; z++) sum += F(t[y + z * 8] * F(st[x + z * 8] / 0x10) / 0x80); s[x + y * 8] = lim(F((sg(sum, 17) + 0x80) / 0x100), -128, 127); }
  return s; }
const MONO = [(a) => Math.min(0xf, F((a + 128 + 8) / 0x10)), (a) => Math.min(7, F((a + 8) / 0x10)) & 0xf, (a) => a + 128, (a) => a & 0xff]; // 4 bits, signed; 8 bits, signed
function colour(Y, Cb, Cr) { const g = -88 * Cb; return [0x100 * Y + 359 * Cr, 0x100 * Y + (g - (((g % 32) + 32) % 32)) - 183 * Cr, 0x100 * Y + 454 * Cb].map((v) => lim(sg(v, 17), -0x8000, 0x7fff)); }
const px = (Y, Cb, Cr, d) => colour(Y, Cb, Cr).map((v) => (d === 24 ? Math.min(0xff, F((v + 0x8000 + 0x80) / 0x100)) : Math.min(0x1f, F((v + 0x8000 + 0x400) / 0x800))));
const px15s = (Y, Cb, Cr) => colour(Y, Cb, Cr).map((v) => Math.min(15, F((v + 0x400) / 0x800)) & 31);
const px24s = (Y, Cb, Cr) => colour(Y, Cb, Cr).map((v) => Math.min(127, F((v + 0x80) / 0x100)) & 0xff);
// a whole picture of fuzz-mdec: blocks, output, and DMA1's order (finding M60): groups of 4 words at 15 bpp, 6 at 24, one from the left block, one from the right
function picture(p) { const S = [], out = []; let i = 0, n = 0; const mono = p.depth < 2; while (p.hw.slice(i).some((h) => h !== 0xfe00)) { const b = block(p.hw, i, mono || n % 6 > 1 ? p.quant.slice(0, 64) : p.quant.slice(64)); i = b.next; S.push(idct(b.c, p.scale)); n++; }
  if (mono) { const f = MONO[p.depth * 2 + p.sign]; for (const b of S) for (let k = 0; k < 64; k += 2 - p.depth) out.push(p.depth ? f(b[k]) : f(b[k]) | (f(b[k + 1]) << 4)); }
  else for (let m = 0; m + 6 <= S.length; m += 6) for (const half of [2, 4]) for (let y = 0; y < 8; y++) for (const side of [0, 1]) for (let x = 0; x < 8; x++) { const c = ((y + (half === 4 ? 8 : 0)) >> 1) * 8 + ((x + side * 8) >> 1), a = [S[m + half + side][y * 8 + x], S[m + 1][c], S[m][c]]; if (p.depth === 2) out.push(...(p.sign ? px24s(...a) : px(...a, 24))); else { const [r, g, b] = p.sign ? px15s(...a) : px(...a, 15), h = r + g * 32 + b * 1024 + p.bit15 * 32768; out.push(h & 255, h >> 8); } }
  return out.slice(0, p.words * 4); }
if (require.main === module) {
  { const Z = require('./fuzzmdec.js'), E = require('./engine.js'), L = E.logs('fuzz-mdec').filter((p) => Z.score(E.text(p))), h = Z.pictures().map((p) => Z.hash(picture(p))); for (const p of [L[0], L[L.length - 1]]) { const w = Z.lines(E.text(p)); console.log('fuzz-mdec', E.unitOf(p), h.filter((x, id) => x === w[id].hash).length + ' of ' + h.length + ' pictures'); } }
  const M = require('./mdec.js'), C = require('./color.js'); const sig = [M.block, M.idct, C.px, C.px15s].map((f) => String(f).slice(0, 90)); if (process.env.SHOW) console.log(sig.join('\n'));
  M.block = (hw, i, qt) => block(hw, i || 0, qt || M.QT); M.idct = (c, st) => idct(c, st || M.ST); M.decode = (hw, qt, st) => M.idct(M.block(hw, 0, qt).c, st).map((v) => v + 128); C.px = px; C.px15s = px15s;
  const E = require('./engine.js'), D = require('./decoded.js'); let N = 0, W = 0; for (const t of D.tests) { let n = 0, w = 0; const seen = new Set(); for (const p of E.logs(t)) { const u = E.unitOf(p); if (seen.has(u)) continue; seen.add(u); for (const c of D.cells(t, E.text(p))) { if (/glitch|behind/.test(c.kind)) continue; c.want.forEach((v, i) => { n++; w += c.got[i] !== v; }); } } console.log(t.padEnd(16), seen.size, 'units, first log each:', n, 'bytes', w, 'wrong'); }
}
