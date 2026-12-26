'use strict';
// hwtests/fuzz-mdec: 1,024 random pictures, of which the consoles print a hash. The pictures are made again as main.cpp makes them (one xorshift32 a picture), decoded by the rules of findings M45 and M44 (mdec.js, color.js) and hashed. node fuzzmdec.js
const E = require('./engine.js'), M = require('./mdec.js'), C = require('./color.js');
function picture(id) {
  let r = Math.imul(0x9E3779B9, id + 1); const rnd = () => { r ^= r << 13; r ^= r >>> 17; r ^= r << 5; return r >>> 0; }; rnd(); rnd();
  const gentle = !(id & 1), quant = [], scale = [], hw = [], u10 = (v) => v & 0x3ff;
  for (let i = 0; i < 32; i++) { const w = gentle ? (rnd() & 0x0f0f0f0f) | 0x02020202 : rnd() % 3 ? (rnd() & 0x3f3f3f3f) | 0x01010101 : 0x10101010; for (let b = 0; b < 32; b += 8) quant.push((w >>> b) & 255); }
  for (let i = 0; i < 64; i++) scale.push(!gentle && rnd() % 4 === 0 && i > 0 && i % 7 === 0 ? (rnd() << 16) >> 16 : M.ST[i]);
  const depth = rnd() & 3, sign = rnd() & 1, bit15 = rnd() & 1, over = rnd() % 8 === 0, mbs = depth < 2 ? 1 + (rnd() % 3) : 1 + (rnd() % 4), n = depth < 2 ? 4 * mbs : 6 * mbs, words = [8 * n, 16 * n, 192 * mbs, 128 * mbs][depth];
  const wide = (lo, hi) => { if (rnd() % 4) { const a = rnd() & lo; return a | (rnd() & 1 ? hi : 0); } return rnd() & 0x3ff; };
  for (let b = 0; b < n; b++) { let k = 0;
    if (gentle) { const dc = (rnd() % 512) - 256; hw.push(((1 + (rnd() % 6)) << 10) | u10(dc)); for (let c = rnd() % 12; c > 0; c--) { const run = rnd() % 6; if (k + run + 1 > 63) break; k += run + 1; hw.push((run << 10) | u10((rnd() % 49) - 24)); } }
    else { const q = rnd() % 64; hw.push((q << 10) | wide(0x7f, 0x380)); for (let c = rnd() % 24; c > 0; c--) { const run = rnd() & 3 ? rnd() % 4 : rnd() % 16; if (!over && k + run + 1 > 63) break; k += run + 1; hw.push((run << 10) | wide(0x3f, 0x3c0)); } }
    hw.push(0xfe00); }
  const size = ((((hw.length + 1) >> 1) + 31) & ~31) >>> 0; while (hw.length < size * 2) hw.push(0xfe00);
  return { id, depth, sign, bit15, quant, scale, hw, words, cmd: ((0x20000000 | (depth << 27) | (sign << 26) | (bit15 << 25) | size) >>> 0).toString(16) };
}
// the bytes DMA1 puts into RAM: in colour each macroblock's four 8x8 parts lie in rows of 16 pixels (finding M60)
function bytes(p, F = { M, C }) {
  const B = [], qy = p.quant.slice(0, 64), qc = p.quant.slice(64), mono = p.depth < 2, end = p.hw.length, out = []; let i = 0;
  while (i < end) { while (i < end && p.hw[i] === 0xfe00) i++; if (i >= end) break; const r = F.M.block(p.hw, i, !mono && B.length % 6 < 2 ? qc : qy); i = r.next; B.push(F.M.idct(r.c, p.scale).map((v) => F.M.mono(v) - 128)); }
  if (mono) { for (const b of B) if (p.depth === 1) for (const v of b) out.push(p.sign ? v & 255 : v + 128); else for (let k = 0; k < 64; k += 2) { const f = (v) => (p.sign ? Math.min(7, (v + 8) >> 4) & 15 : Math.min(15, (v + 136) >> 4)); out.push(f(b[k]) | (f(b[k + 1]) << 4)); } }
  else for (let m = 0; m + 6 <= B.length; m += 6) for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) { const c = (y >> 1) * 8 + (x >> 1), a = [B[m + 2 + (y >> 3) * 2 + (x >> 3)][(y & 7) * 8 + (x & 7)], B[m + 1][c], B[m][c]];
    if (p.depth === 2) out.push(...(p.sign ? F.C.px24s(...a) : F.C.px(...a, 24))); else { const v = p.sign ? F.C.px15s(...a) : F.C.px(...a, 15), h = v[0] | (v[1] << 5) | (v[2] << 10) | (p.bit15 << 15); out.push(h & 255, h >> 8); } }
  const o = out.slice(0, p.words * 4); while (o.length < p.words * 4) o.push([0xef, 0xbe, 0xad, 0xde][o.length & 3]); return o;
}
const hash = (b) => { let h = 2166136261; for (const v of b) h = Math.imul(h ^ v, 16777619); return (h >>> 0).toString(16); };
let P = null; const pictures = () => (P ??= Array.from({ length: 1024 }, (_, id) => picture(id)));
const lines = (t) => { const o = {}; for (const m of t.matchAll(/^M (\d+) ([0-9a-f]+) (\d+) (\S+)/gm)) o[+m[1]] = { cmd: m[2], hash: m[4] }; return o; };
const KIND = { mono: (p) => p.depth < 2, colour: (p) => p.depth > 1, 'signed 24': (p) => p.depth === 2 && p.sign, 'signed 15': (p) => p.depth === 3 && p.sign, '4 bits': (p) => p.depth === 0 && !p.sign, 'signed 4': (p) => p.depth === 0 && p.sign, all: () => true };
let H = null; // the rule's hashes, once
// score(text) -> { kind: [right, pictures] }; null for a log of an older build, whose pictures are others
function score(t, F) { const L = lines(t); if (Object.keys(L).length !== 1024 || pictures().some((p) => L[p.id].cmd !== p.cmd)) return null; const h = F ? pictures().map((p) => hash(bytes(p, F))) : (H ??= pictures().map((p) => hash(bytes(p)))), r = {}; for (const k in KIND) { const q = pictures().filter(KIND[k]); r[k] = [q.filter((p) => L[p.id].hash === h[p.id]).length, q.length]; } return r; }
module.exports = { picture, bytes, hash, score, lines, pictures };
if (require.main === module) for (const p of E.logs('fuzz-mdec')) { const s = score(E.text(p)); console.log(p.split('/').slice(0, -1).join('/').padEnd(34), s ? Object.entries(s).map(([k, [a, b]]) => k + ' ' + a + '/' + b).join(', ') : 'another build'); }
