// The MDEC's decoder written from the chapter's rules (not from our emulator): halfwords in, 64 output bytes out (8-bit mono, unsigned).
const zig = [0,1,5,6,14,15,27,28,2,4,7,13,16,26,29,42,3,8,12,17,25,30,41,43,9,11,18,24,31,40,44,53,10,19,23,32,39,45,52,54,20,22,33,38,46,51,55,60,21,34,37,47,50,56,59,61,35,36,48,49,57,58,62,63];
const zag = []; zig.forEach((z, i) => (zag[z] = i));
const s10 = (v) => ((v & 0x3ff) ^ 0x200) - 0x200, fl = Math.floor;
const QT = [2,16,16,19,16,19,22,22,22,22,22,22,26,24,26,27,27,27,26,26,26,26,27,27,27,29,29,29,34,34,34,29,29,29,27,27,29,29,32,32,34,34,37,38,37,35,35,34,35,38,38,40,40,40,48,48,46,46,56,56,58,69,69,83];
const ST = '5A825A825A825A825A825A825A825A827D8A6A6D471C18F8E707B8E395928275764130FBCF0489BE89BECF0430FB76416A6DE7078275B8E3471C7D8A18F895925A82A57DA57D5A825A82A57DA57D5A82471C827518F86A6D9592E7077D8AB8E330FB89BE7641CF04CF04764189BE30FB18F8B8E36A6D82757D8A9592471CE707'.match(/..../g).map((h) => (parseInt(h, 16) << 16) >> 16);
const R = { p1: 10, s1: 4, p2: 8, s2: 8, t2: 12, odd: 1, floor: 1, order: 0, clamp: 1, q0max: 0, w1: 1, w2: 1, sat9: 1, end63: 1, keep: 1 };
// a coefficient in halves
function half(level, q, k, qt) { let v = q === 0 ? level * 4 : k === 0 ? 2 * level * qt[0] : (R.floor ? fl : Math.trunc)(level * q * qt[k] / 4); if (R.clamp) v = Math.max(-0x800, Math.min(0x7ff, v)); if (R.q0max) v = Math.max(-0x7ff, v); if (R.odd && q !== 0 && v !== 0 && (v & 1) === 0) v -= Math.sign(v); return v; }
function block(hw, i, qt = QT) { const c = new Array(64).fill(0); while (hw[i] === 0xfe00) i++; const q = (hw[i] >> 10) & 63; let k = 0; const put = (v) => { c[q === 0 ? k : zag[k]] = v * 8; }; put(half(s10(hw[i]), q, 0, qt)); for (i++; i < hw.length; i++) { k += ((hw[i] >> 10) & 63) + 1; if (k > 63) { if (hw[i] === 0xfe00 || !R.keep) i++; break; } put(half(s10(hw[i]), q, k, qt)); if (R.end63 && k === 63) { i++; break; } } return { c, next: i }; }
function idct(c, st = ST) { const t = new Array(64), o = new Array(64), t2 = (v) => R.t2 === 12 ? (v >> 4) * 2 : v >> 3;
  const src1 = R.order ? (y, z) => c[y * 8 + z] : (y, z) => c[y + z * 8];
  for (let x = 0; x < 8; x++) for (let y = 0; y < 8; y++) { let s = 0; for (let z = 0; z < 8; z++) s += fl(src1(y, z) * (st[x + z * 8] >> 3) / 2 ** R.p1); t[x + y * 8] = R.w1 ? wrap(fl(s / 2 ** R.s1), 13) : fl(s / 2 ** R.s1); }
  for (let x = 0; x < 8; x++) for (let y = 0; y < 8; y++) { let s = 0; for (let z = 0; z < 8; z++) s += fl(t[y + z * 8] * t2(st[x + z * 8]) / 2 ** R.p2); if (R.w2) s = wrap(s, 17); o[R.order ? y + x * 8 : x + y * 8] = fl((s + 2 ** (R.s2 - 1)) / 2 ** R.s2); }
  return o; }
const wrap = (v, b) => { const m = 2 ** b; return ((v % m) + m + m / 2) % m - m / 2; };
const mono = (v) => { if (!R.sat9) v = ((v & 0x1ff) ^ 0x100) - 0x100; return Math.max(-128, Math.min(127, v)) + 128; };
module.exports = { R, QT, ST, zag, half, block, idct, mono, decode: (hw, qt, st) => idct(block(hw, 0, qt).c, st).map(mono) };
