'use strict';
// node cold.js <hwtests/build/x.exe> [max million instructions]: which probes of a test run with an instruction cache miss between their last store to GP0 and their read of GPUSTAT.
// It follows the program's own instructions, one by one, with a 4 KB direct-mapped cache (lines of 4 words, a miss fills from the missed word to the line's end). It knows no times and no GPU:
// GPUSTAT always reads "ready", GPUREAD 0, timers count up, BIOS calls and syscalls return at once. So it says WHERE the code comes from, nothing else.
// As a module: trace(file, max) -> [{ at: address of the read, k: instructions between store and read less the ones that are always there (NOPs run), miss: lines loaded in between, words, gap: misses between the first and the last store }]
const fs = require('fs');
function trace(file, max = 40e6, opt = {}) {
  const b = fs.readFileSync(file), load = b.readUInt32LE(0x18) & 0x1FFFFFFF, M = new Uint8Array(0x200000), D = new DataView(M.buffer), S = new DataView(new ArrayBuffer(1024)); M.set(b.subarray(0x800), load);
  const bss = b.readUInt32LE(0x28), bl = b.readUInt32LE(0x2C); void bss; void bl;
  const R = new Int32Array(32); let hi = 0, lo = 0, pc = b.readUInt32LE(0x10) >>> 0, np = (pc + 4) >>> 0; R[29] = R[30] = 0x801FFF00 | 0; R[28] = b.readUInt32LE(0x14); R[31] = 0xBFC00000 | 0;
  const tag = new Int32Array(256).fill(-1), val = new Uint8Array(256), when = new Float64Array(256).fill(-1e9); let T = 0, sr = 0;
  const out = []; let P = null, calls = {};
  const io = (a) => { if (a === 0x1F801814) return (opt.stat ? opt.stat(T) : 0x5E000000 ^ (T & 64 ? 0x80000000 : 0)) | 0; if (a === 0x1F801810) return 0; if (a >= 0x1F801100 && a < 0x1F801130) return (a & 15) === 0 ? (T * 7 >> 1) & 0xFFFF : 0x1C00; if (a === 0x1F801070) return 0x7FF; return 0; };
  const rd = (a, n, sg) => { a >>>= 0; if (a >= 0x1F800000 && a < 0x1F800400 || (a & 0x1FFFFFFF) >= 0x1F800000 && (a & 0x1FFFFFFF) < 0x1F800400) { a &= 1023; return n === 4 ? S.getInt32(a, true) : n === 2 ? (sg ? S.getInt16(a, true) : S.getUint16(a, true)) : sg ? S.getInt8(a) : S.getUint8(a); } const p = a & 0x1FFFFFFF; if (p < 0x800000) { const q = p & 0x1FFFFF; return n === 4 ? D.getInt32(q, true) : n === 2 ? (sg ? D.getInt16(q, true) : D.getUint16(q, true)) : sg ? D.getInt8(q) : D.getUint8(q); } const v = io(p & ~3) >> ((p & 3) * 8); return n === 4 ? v : n === 2 ? (sg ? v << 16 >> 16 : v & 0xFFFF) : sg ? v << 24 >> 24 : v & 255; };
  const wr = (a, n, v) => { a >>>= 0; const p = a & 0x1FFFFFFF; if (sr & 0x10000) { tag[(p >> 4) & 255] = -1; val[(p >> 4) & 255] = 0; return; } if (p >= 0x1F800000 && p < 0x1F800400) { const q = p & 1023; n === 4 ? S.setInt32(q, v, true) : n === 2 ? S.setInt16(q, v, true) : S.setInt8(q, v); return; } if (p < 0x800000) { const q = p & 0x1FFFFF; n === 4 ? D.setInt32(q, v, true) : n === 2 ? D.setInt16(q, v, true) : D.setInt8(q, v); } };
  let ld = 0, lv = 0; // load delay
  const setl = (r, v) => { ld = r; lv = v; };
  for (; T < max; T++) {
    const p = pc & 0x1FFFFFFF;
    if (p === 0xA0 || p === 0xB0 || p === 0xC0) { calls[p.toString(16) + ':' + (R[9] & 255).toString(16)] = (calls[p.toString(16) + ':' + (R[9] & 255).toString(16)] || 0) + 1; if (p === 0xA0 && (R[9] & 255) === 0x44) val.fill(0); R[2] = 1; pc = R[31] >>> 0; np = (pc + 4) >>> 0; ld = 0; continue; }
    if (p >= 0x200000) { break; }
    if ((pc >>> 29) !== 5) { const L = (p >> 4) & 255, w = (p >> 2) & 3, t = p >> 12; if (tag[L] !== t || !(val[L] >> w & 1)) { if (tag[L] !== t) val[L] = 0; tag[L] = t; val[L] |= (15 << w) & 15; when[L] = T; if (P) { P.miss++; P.words += 4 - w; P.where.push(P.n); } } } else if (P) P.unc++;
    const op = D.getUint32(p & 0x1FFFFF, true), at = pc; pc = np; np = (np + 4) >>> 0; if (P) { P.n++; if (op === 0) P.nops++; }
    const rs = (op >>> 21) & 31, rt = (op >>> 16) & 31, rdr = (op >>> 11) & 31, im = op << 16 >> 16, A = R[rs], B = R[rt], pl = ld, pv = lv; ld = 0; let wreg = 0, wv = 0; const br = (c) => { if (c) np = (at + 4 + (im << 2)) >>> 0; };
    switch (op >>> 26) {
      case 0: switch (op & 63) { case 0: wreg = rdr; wv = B << ((op >>> 6) & 31); break; case 2: wreg = rdr; wv = B >>> ((op >>> 6) & 31); break; case 3: wreg = rdr; wv = B >> ((op >>> 6) & 31); break; case 4: wreg = rdr; wv = B << (A & 31); break; case 6: wreg = rdr; wv = B >>> (A & 31); break; case 7: wreg = rdr; wv = B >> (A & 31); break;
        case 8: np = A >>> 0; break; case 9: wreg = rdr; wv = at + 8; np = A >>> 0; break; case 12: R[2] = 1; break; case 13: break; case 16: wreg = rdr; wv = hi; break; case 17: hi = A; break; case 18: wreg = rdr; wv = lo; break; case 19: lo = A; break;
        case 24: { const x = BigInt(A) * BigInt(B); lo = Number(BigInt.asIntN(32, x)); hi = Number(BigInt.asIntN(32, x >> 32n)); break; } case 25: { const x = BigInt(A >>> 0) * BigInt(B >>> 0); lo = Number(BigInt.asIntN(32, x)); hi = Number(BigInt.asIntN(32, x >> 32n)); break; }
        case 26: if (B) { lo = (A / B) | 0; hi = A % B; } break; case 27: if (B) { lo = ((A >>> 0) / (B >>> 0)) | 0; hi = ((A >>> 0) % (B >>> 0)) | 0; } break;
        case 32: case 33: wreg = rdr; wv = A + B; break; case 34: case 35: wreg = rdr; wv = A - B; break; case 36: wreg = rdr; wv = A & B; break; case 37: wreg = rdr; wv = A | B; break; case 38: wreg = rdr; wv = A ^ B; break; case 39: wreg = rdr; wv = ~(A | B); break; case 42: wreg = rdr; wv = A < B ? 1 : 0; break; case 43: wreg = rdr; wv = (A >>> 0) < (B >>> 0) ? 1 : 0; break; default: throw new Error('fn ' + (op & 63) + ' at ' + at.toString(16)); } break;
      case 1: { const link = (rt & 0x1E) === 0x10, c = rt & 1 ? A >= 0 : A < 0; if (link) { wreg = 31; wv = at + 8; } br(c); break; }
      case 3: wreg = 31; wv = at + 8; /* falls through */ case 2: np = ((at & 0xF0000000) | ((op & 0x3FFFFFF) << 2)) >>> 0; break;
      case 4: br(A === B); break; case 5: br(A !== B); break; case 6: br(A <= 0); break; case 7: br(A > 0); break;
      case 8: case 9: wreg = rt; wv = A + im; break; case 10: wreg = rt; wv = A < im ? 1 : 0; break; case 11: wreg = rt; wv = (A >>> 0) < (im >>> 0) ? 1 : 0; break; case 12: wreg = rt; wv = A & (op & 0xFFFF); break; case 13: wreg = rt; wv = A | (op & 0xFFFF); break; case 14: wreg = rt; wv = A ^ (op & 0xFFFF); break; case 15: wreg = rt; wv = op << 16; break;
      case 16: if (rs === 0) setl(rt, rdr === 12 ? sr : 0); else if (rs === 4 && rdr === 12) sr = B; break; case 18: if (rs === 0 || rs === 2) setl(rt, 0); break;
      case 32: setl(rt, rd(A + im, 1, 1)); break; case 33: setl(rt, rd(A + im, 2, 1)); break; case 36: setl(rt, rd(A + im, 1, 0)); break; case 37: setl(rt, rd(A + im, 2, 0)); break;
      case 35: { const a = (A + im) >>> 0; setl(rt, rd(a, 4)); if ((a & 0x1FFFFFFF) === 0x1F801814 && P) { out.push({ at, sw: P.sw, k: P.nops, n: P.n, miss: P.miss, words: P.words, unc: P.unc, gap: P.gap, stores: P.stores, where: P.where, T, cmd: P.cmd, own: P.own }); P = null; } break; }
      case 34: case 38: { const a = A + im, q = a & ~3, o = a & 3, m = rd(q, 4), old = pl === rt ? pv : B; setl(rt, (op >>> 26) === 34 ? (o === 3 ? m : (m << (24 - 8 * o)) | (old & ((1 << (24 - 8 * o)) - 1))) : (o === 0 ? m : (m >>> (8 * o)) | (old & ~((-1) >>> (8 * o))))); break; }
      case 40: wr(A + im, 1, B); break; case 41: wr(A + im, 2, B); break;
      case 43: { const a = (A + im) >>> 0; wr(a, 4, B); if ((a & 0x1FFFFFFF) === 0x1F801810) { P = { own: T - when[(at >> 4) & 255], sw: at, n: 0, nops: 0, miss: 0, words: 0, unc: 0, gap: P ? P.gap.concat([[P.n, P.miss]]) : [], stores: P ? P.stores + 1 : 1, where: [], cmd: B >>> 24 }; } break; }
      case 42: case 46: { const a = A + im, q = a & ~3, o = a & 3, m = rd(q, 4); wr(q, 4, (op >>> 26) === 42 ? (o === 3 ? B : (m & ~((1 << (8 * o + 8)) - 1)) | (B >>> (24 - 8 * o))) : (o === 0 ? B : (B << (8 * o)) | (m & ((1 << (8 * o)) - 1)))); break; }
      case 50: case 58: break;
      default: throw new Error('op ' + (op >>> 26) + ' at ' + at.toString(16));
    }
    if (pl && pl !== wreg && !(ld === pl)) R[pl] = pv; if (wreg) R[wreg] = wv; R[0] = 0;
  }
  out.end = { T, pc: pc.toString(16), calls }; return out;
}
module.exports = { trace };
if (require.main === module) { const o = trace(process.argv[2], (+process.argv[3] || 40) * 1e6); console.log(o.end, o.length, 'reads'); const G = {}; for (const r of o) { const k = r.at.toString(16); (G[k] ??= []).push(r); } const by = {}; for (const a in G) { const L = G[a], q = L.at(-1); (by[q.stores + ' ' + (q.n - q.k)] ??= []).push(q.k + ':' + q.miss + (q.where.length ? '@' + q.where.join('/') : '')); } for (const x in by) console.log('stores / other instructions', x, by[x].length, by[x].slice(0, 90).join(' ').slice(0, 1500)); }
