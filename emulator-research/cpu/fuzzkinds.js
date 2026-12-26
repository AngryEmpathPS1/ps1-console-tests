'use strict';
// Turns a random program of fuzz-cpu / fuzz-trail (fuzzcpu.js: gen, exec) into the list cputime.js takes, with what the test runs before and behind it.
const N = { k: 'nop' }, T2 = (dst, src) => ({ k: 'io', t2: 1, dst, b64: 'T', ...(src ? { src } : {}) });
// before the first timer read: five stores to the stack, eight loads of the start registers, no-ops
const PRE = [N, ...[0, 4, 8, 12, 16].map(() => ({ k: 'st', blk: 'sp', b64: 'sp', src: [31] })), ...[8, 9, 10, 11, 12, 13, 14, 15].map((r) => ({ k: 'ram', b64: 'regs', dst: r })), N, N, N, N, N, N, N, N, N, N, T2(2), N, N, N];
const POST = [N, N, T2(3), N, N, N];
function kinds(P, x) {
  return P.code.map((w, n) => {
    const op = w >>> 26, rs = (w >>> 21) & 31, rt = (w >>> 16) & 31, rd = (w >>> 11) & 31, fn = w & 63, im = w & 0xffff; if (!w) return N;
    if (op === 0) {
      if (fn === 0) return { k: 'nop', src: [rt], w: rd };
      if (fn === 0x10 || fn === 0x12) return { k: 'mf', src: [], w: rd };
      if (fn === 0x19) { const a = x.rs0[n]; return { k: 'mul', lat: a < 0x800 ? 7 : a < 0x100000 ? 10 : 14, src: [rs, rt] }; }   // finding 7
      if (fn === 0x1b) return { k: 'mul', lat: 37, src: [rs, rt] };
      return { k: 'nop', src: [rs, rt], w: rd };
    }
    if (op === 0x0d) return { k: 'nop', src: [rs, rt], w: rt };
    const page = rs === 16 ? 'A' : 'B'; if (rs === 18) return { k: im === 0xdae ? 'spu' : 'io', b64: 'io' + (im >> 6), dst: 0, src: [] };
    if (op >= 0x28) return rs === 17 ? { k: 'spad', sps: 1, src: [rt] } : { k: 'st', blk: page, b64: page + (im >> 6), src: [rt], kst: 1 };
    return rs === 17 ? { k: 'spad', dst: rt, src: [rt] } : { k: 'ram', b64: page + (im >> 6), dst: rt, src: [rt] };
  });
}
// the cold run: the program is called from a routine elsewhere in the cache
function cprog(K) {
  const Q = []; let a = 1024 + 24; for (const x of [T2(2, [2]), N, { k: 'nop', jmp: 1 }, N]) Q.push({ ...x, a: a++ });
  K.forEach((x, i) => Q.push({ ...x, a: i })); Q.push({ k: 'nop', jmp: 1, a: K.length }, { k: 'nop', a: K.length + 1 });
  for (const x of [T2(3, [3]), N, N, N]) Q.push({ ...x, a: a++ }); return Q;
}
module.exports = { kinds, PRE, POST, cprog };
