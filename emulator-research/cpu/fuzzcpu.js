'use strict';
// hwtests/fuzz-cpu outside a console: the generator of its 4,096 programs (its main.cpp), an interpreter for their values written from the rules of the page, and the hash the test prints.
// node fuzzcpu.js  -> programs whose hash is the consoles'
const mul32 = Math.imul; let rng = 0; const rnd = () => { rng ^= rng << 13; rng ^= rng >>> 17; rng ^= rng << 5; return rng >>> 0; };
const R = (fn, rs, rt, rd, sa) => ((rs << 21) | (rt << 16) | (rd << 11) | (sa << 6) | fn) >>> 0, I = (op, rs, rt, im) => ((op << 26) | (rs << 21) | (rt << 16) | (im & 0xffff)) >>> 0;
// C++ leaves the order in which a call's arguments are worked out to the compiler: the build in hwtests/build takes them left to right (the hashes decide it)
const T = () => 8 + rnd() % 8, IOW = [0x74, 0xf0, 0x814, 0x44];
function gen1() {
  const k = rnd() % 100, base = rnd() & 1 ? 16 : 19; const r3 = (fn) => { const rs = T(), rt = T(), rd = T(); return R(fn, rs, rt, rd, 0); }, ld = (op, f) => { const rt = T(), im = f(); return I(op, base, rt, im); };
  if (k < 20) return 0; if (k < 30) return r3(0x21); if (k < 36) return r3(0x26); if (k < 40) { const rt = T(), rd = T(), sa = rnd() % 32; return R(0, 0, rt, rd, sa); } if (k < 44) { const rs = T(), rt = T(), im = rnd(); return I(0x0d, rs, rt, im); }
  const w = () => (rnd() % 64) * 4, h = () => (rnd() % 128) * 2, b = () => rnd() % 256;
  if (k < 52) return ld(0x23, w); if (k < 56) return ld(0x25, h); if (k < 59) return ld(0x21, h); if (k < 62) return ld(0x24, b); if (k < 64) return ld(0x20, b);
  if (k < 71) return ld(0x2b, w); if (k < 74) return ld(0x29, h); if (k < 76) return ld(0x28, b);
  if (k < 79) { const rt = T(), im = w(); return I(0x23, 17, rt, im); } if (k < 81) { const rt = T(), im = w(); return I(0x2b, 17, rt, im); }
  if (k < 87) return I(0x23, 18, 0, IOW[rnd() % 4]); if (k < 90) return I(0x25, 18, 0, 0x110); if (k < 92) return I(0x25, 18, 0, 0xdae);
  if (k < 95) { const rs = T(), rt = T(); return R(0x19, rs, rt, 0, 0); } if (k < 96) { const rs = T(), rt = T(); return R(0x1b, rs, rt, 0, 0); }
  if (k < 98) return R(0x10, 0, 0, T(), 0); return R(0x12, 0, 0, T(), 0);
}
function gen(id) { rng = mul32(0x9e3779b9, id + 1); rnd(); rnd(); const regs = [], master = [], code = []; for (let i = 0; i < 8; i++) regs.push(rnd()); for (let i = 0; i < 128; i++) master.push(rnd()); for (let i = 0; i < 16; i++) code.push(gen1()); return { regs, master, code }; }
// the values. Returns { hash, unknown (HI or LO read before anything set it), rs: the first operand of each multiply }
function exec(P) {
  const r = new Uint32Array(32); for (let i = 0; i < 8; i++) r[8 + i] = P.regs[i]; let hi = 0, lo = 0, know = false, unknown = false; const rs0 = {};
  const A = new Uint8Array(256), B = new Uint8Array(256), S = new Uint8Array(256), put = (m, i, v) => { for (let k = 0; k < 4; k++) m[i * 4 + k] = v >>> (8 * k); }, get = (m, i) => (m[i * 4] | (m[i * 4 + 1] << 8) | (m[i * 4 + 2] << 16) | (m[i * 4 + 3] << 24)) >>> 0;
  for (let i = 0; i < 64; i++) { put(A, i, P.master[i]); put(B, i, P.master[64 + i]); put(S, i, P.master[i] ^ 0x5a5a5a5a); }
  let pend = null; // a loaded value waits one instruction
  P.code.forEach((w, n) => {
    const op = w >>> 26, rs = (w >>> 21) & 31, rt = (w >>> 16) & 31, rd = (w >>> 11) & 31, sa = (w >>> 6) & 31, fn = w & 63, im = w & 0xffff; let wr = -1, v = 0, next = null; const a = r[rs], b = r[rt];
    if (op === 0) { if (fn === 0) { wr = rd; v = b << sa; } else if (fn === 0x21) { wr = rd; v = a + b; } else if (fn === 0x26) { wr = rd; v = a ^ b; } else if (fn === 0x10 || fn === 0x12) { wr = rd; v = fn === 0x10 ? hi : lo; if (!know) unknown = true; }
      else if (fn === 0x19) { const p = BigInt(a) * BigInt(b); lo = Number(p & 0xffffffffn); hi = Number(p >> 32n); know = true; rs0[n] = a; } else if (fn === 0x1b) { if (b) { lo = Math.floor(a / b); hi = a % b; } else { lo = 0xffffffff; hi = a; } know = true; } }
    else if (op === 0x0d) { wr = rt; v = a | im; }
    else { const m = rs === 16 ? A : rs === 19 ? B : rs === 17 ? S : null;
      if (op >= 0x28) { const n2 = op === 0x2b ? 4 : op === 0x29 ? 2 : 1; for (let k = 0; k < n2; k++) m[im + k] = b >>> (8 * k); }
      else if (m) { const h = m[im] | (m[im + 1] << 8); next = { rt, v: op === 0x23 ? get(m, im >> 2) : op === 0x25 ? h : op === 0x21 ? (h << 16) >> 16 : op === 0x24 ? m[im] : (m[im] << 24) >> 24 }; } }
    if (pend && !(next && next.rt === pend.rt)) r[pend.rt] = pend.v; if (wr > 0) r[wr] = v; r[0] = 0; pend = next; });
  if (pend) r[pend.rt] = pend.v; let h = 2166136261; const add = (v) => { h = mul32(h ^ v, 16777619); };
  for (let i = 8; i < 16; i++) add(r[i]); for (let i = 0; i < 64; i++) { add(get(A, i)); add(get(B, i)); } for (let i = 0; i < 64; i++) add(get(S, i));
  return { hash: (h >>> 0).toString(16).padStart(8, '0'), unknown, rs0 };
}
module.exports = { gen, exec };
if (require.main === module) { const E = require('./engine.js'), log = E.logs('fuzz-cpu').find((p) => /7001/.test(p)); let ok = 0, un = 0, bad = []; for (const m of E.text(log).matchAll(/^P (\d+) \d+ \d+ \d+ \d+ (\w{8})/gm)) { const x = exec(gen(+m[1])); if (x.hash === m[2]) ok++; else if (x.unknown) un++; else bad.push(m[1]); } console.log('same hash', ok, 'HI/LO of an earlier program', un, 'wrong', bad.length, bad.slice(0, 20).join(' ')); }
