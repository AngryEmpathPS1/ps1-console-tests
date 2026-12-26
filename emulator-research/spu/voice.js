// A voice of the sound chip, written from the rules of spu.md and from nothing else (no emulator's source). It exists to test the page: give it the registers and the sample data a test
// used, and compare what it says the capture ring holds with what a console's ring held. fuzz.js does that for hwtests/fuzz-spu's 1,024 voices.
//   gauss()                 the 512 entries of the interpolation table (tables.json)
//   decode(bytes, p1, p2)   one 16-byte ADPCM block -> { s: 28 samples, p1, p2 }
//   run({ ... })            one voice from key-on -> { ring, maxP, cut }
// R holds each rule that could be otherwise, so that fuzz.js can put the other rule in and count what breaks.
const R = { interp: 'sum of >>14, then >>1', filter: 'two >>5, then >>1', slow: 'from 6000h', decayEnd: 'below (S+1)*800h', below: 'one sample', clip: 0x3FFF, modMask: -2, modLag: 0, end: 19, sh30: true, bigShift: -128, noPred: true };
let G = null;
function gauss() { return (G ??= require('./tables.json').gauss); }
const clamp = (x) => (x > 32767 ? 32767 : x < -32768 ? -32768 : x);
const F1 = [0, 60, 115, 98, 122], F2 = [0, 0, -52, -55, -60];
function decode(b, p1, p2, o = 0) {
  const sh = b[o] & 15, f = b[o] >> 4, k = R.noPred ? f : f & 7, a = F1[k] || (k > 4 && !R.noPred ? 122 : 0), c = F2[k] || (k > 4 && !R.noPred ? -60 : 0), s = new Int16Array(28);
  for (let i = 0; i < 28; i++) {
    const n = (b[o + 2 + (i >> 1)] >> ((i & 1) * 4)) & 15, x = (n << 28) >> 16; // the nibble in bits 15 to 12, signed
    const t = sh > 12 ? (R.bigShift === 'as 9' ? x >> 9 : R.bigShift === 'plain' ? x >> sh : n & 8 ? R.bigShift : 0) : x >> sh;
    const p = R.filter === 'two >>5, then >>1' ? (((p1 * a) >> 5) + ((p2 * c) >> 5)) >> 1 : R.filter === 'two >>6' ? ((p1 * a) >> 6) + ((p2 * c) >> 6) : R.filter === '+32, >>6' ? (p1 * a + p2 * c + 32) >> 6 : (p1 * a + p2 * c) >> 6;
    const v = clamp(t + p); s[i] = v; p2 = p1; p1 = v;
  }
  return { s, p1, p2 };
}
function inter(g, i, oldest, older, old, nw) {
  const a = g[0xFF - i] * oldest, b = g[0x1FF - i] * older, c = g[0x100 + i] * old, d = g[i] * nw;
  return R.interp === 'sum of >>14, then >>1' ? ((a >> 14) + (b >> 14) + (c >> 14) + (d >> 14)) >> 1 : R.interp === 'sum of >>15' ? (a >> 15) + (b >> 15) + (c >> 15) + (d >> 15) : (a + b + c + d) >> 15;
}
// one envelope step at this rate and level: [period in samples, step]. rate = shift << 2 | step
function envStep(rate, dec, exp, level) {
  let sh = rate >> 2; const knee = exp && !dec && (R.slow === 'from 6000h' ? level >= 0x6000 : level > 0x6000); if (knee) { sh += 2; if (sh > 31) sh = R.sh30 ? sh - 16 : 31; } // past 6000h the shift is 2 larger; 32 and 33 wrap to 16 and 17
  let st = 7 - (rate & 3); const P = 1 << Math.min(15, Math.max(0, sh - 11)); if (dec) st = ~st; st <<= Math.max(0, 11 - sh);
  if (exp && dec) st = (st * level) >> 15;
  return [P, st];
}
// run: { ram, start (byte address), pitch, adsr1, adsr2, onset (ring index of the envelope's first step), c (the envelope counter less the ring index), len, mod (ring index -> the modulating voice's output) or null,
// p1, p2 (the decoder's history), first (samples of a shortened first block), off (the ring index of the first release sample), log }. maxP: the longest period the envelope waited on; cut: the ring index of the first sample an end block without repeat silenced, or -1.
function run(q) {
  const g = gauss(), ram = q.ram, len = q.len, ring = new Int16Array(len), s = [], flags = []; let addr = q.start, rep = q.rep ?? q.start, p1 = q.p1 || 0, p2 = q.p2 || 0;
  const more = () => { const fl = ram[addr + 1]; if (fl & 4) rep = addr; const d = decode(ram, p1, p2, addr); p1 = d.p1; p2 = d.p2; flags.push(fl); for (const x of d.s) s.push(x); addr = fl & 1 ? rep : addr + 16; };
  if (q.first) { s.push(...q.first.s); flags.push(q.first.flag); p1 = q.first.p1; p2 = q.first.p2; if (q.first.flag & 4) rep = q.start; addr = q.first.flag & 1 ? rep : q.start + 16; } // a first block of fewer samples (an odd start address)
  const base = q.first ? q.first.s.length - 28 : 0; const at = (k) => { while (k >= s.length) more(); return s[k]; };
  const sl = ((q.adsr1 & 15) + 1) << 11; let pos = 0, level = 0, phase = 'A', maxP = 1, cut = -1, seen = 0, under = -1; // pos >> 12: the oldest of the four samples
  for (let i = q.onset - 2; i < len; i++) { // the position starts to move two samples before the envelope's first step
    const ip = pos >> 12;
    if (i === q.off) phase = 'R'; // Key Off: from this sample on the release rate
    if (i >= q.onset && phase !== 'X') {
      if (i === under) level = 0;
      else {
        const [rate, dec, exp] = phase === 'A' ? [(q.adsr1 >> 8) & 0x7F, 0, q.adsr1 >> 15] : phase === 'D' ? [((q.adsr1 >> 4) & 15) << 2, 1, 1] : phase === 'R' ? [(q.adsr2 & 31) << 2, 1, (q.adsr2 >> 5) & 1] : [(q.adsr2 >> 6) & 0x7F, (q.adsr2 >> 14) & 1, q.adsr2 >> 15];
        if (rate !== 0x7F && !(phase === 'R' && rate === 0x7C)) {
          const [P, st] = envStep(rate, dec, exp, level); if (P > maxP) maxP = P;
          if (((i + q.c) & (P - 1)) === P >> 1) {
            const was = level; level += st;
            if (!dec) { if (level > 0x7FFF) level = 0x7FFF; } else if (level < 0) { if (was > 0 && R.below === 'one sample') under = i + 1; else level = 0; } // the raw negative level for one sample, then 0
            if (phase === 'A') { if (level === 0x7FFF) phase = 'D'; } else if (phase === 'D' && (R.decayEnd === 'below (S+1)*800h' ? level < sl : level <= sl)) phase = 'S';
            if (q.log) q.log.push([i, phase, level]);
          }
        }
      }
    }
    while (seen * 28 + base + R.end - 3 <= ip) { at(seen * 28 + base + 27); if ((flags[seen] & 3) === 1 && cut < 0) cut = i + 1; seen++; } // the oldest tap is the block's sample 16: an end without repeat silences the next sample
    if (cut >= 0 && i >= cut) { level = 0; phase = 'X'; }
    if (i >= 0) ring[i] = (inter(g, (pos >> 4) & 0xFF, at(ip), at(ip + 1), at(ip + 2), at(ip + 3)) * level) >> 15;
    let st = q.pitch; if (q.mod) st = ((((st << 16) >> 16) * ((q.mod(i - R.modLag) & R.modMask) + 0x8000)) >> 15) & 0xFFFF;
    pos += st > 0x3FFF ? R.clip : st;
  }
  return { ring, maxP, cut };
}
module.exports = { R, gauss, decode, run, clamp, envStep, inter };
