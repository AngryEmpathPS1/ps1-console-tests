// hwtests/spu-noise's sign bits against the generator of spu.md and against psx-spx's timer. node noise.js
// ONE counter N serves a whole log: the four rows of a shift are read a whole number of turns of the ring apart, so N mod 512 at the ring's index 0 is the same for all rows of a log (that is a test, not an assumption: fit() finds one or none).
//   tick n = N / 2^(14 - shift) where that is whole; the register moves on tick n if MASK[step] has bit n mod 8 (1, 3, 5, 7 always; 2 from step 1 on; 6 from step 2 on; 4 at step 3; 0 never). At shift 15 two ticks fall in a sample and the register moves once.
// The ring is silent up to the Key On: a row is read from its first negative sample on. Every bit the feedback had to give (from the 17th move on) must be s15 ^ s12 ^ s11 ^ s10 ^ 1.
const MASK = [0xAA, 0xAE, 0xEE, 0xFE], FREE = [0xAA, 0xBA, 0xEE, 0xFE]; // FREE: this page's first table (step 1's extra move on tick 3 of 0-7 when 0 is a move), which had a phase of its own for every row
function rows(text) { const L = text.split('\n'), R = []; for (let i = 0; i < L.length; i++) { const m = /^ shift +(\d+) step (\d): flips +(\d+) +lo +(-?\d+) hi +(-?\d+)/.exec(L[i]); if (!m) continue; const b = []; for (let k = 1; k <= 2; k++) for (const w of L[i + k].trim().split(/\s+/)) for (let j = 31; j >= 0; j--) b.push((parseInt(w, 16) >>> j) & 1); R.push({ sh: +m[1], st: +m[2], flips: +m[3], lo: +m[4], hi: +m[5], bits: b, line: i + 1, src: L[i] }); } return R; }
function moves(sh, mask) { if (sh === 15) return (N) => ((mask >> (2 * N & 7)) | (mask >> (2 * N + 1 & 7))) & 1; const g = 1 << (14 - sh); return (N) => N % g === 0 && (mask >> ((N / g) & 7)) & 1; }
// does the row fit with counter X at index 0? -1: no; else the number of bits the feedback made
function at(r, X, mask = MASK) {
  const mv = moves(r.sh, mask[r.st]), b = r.bits, f = b.indexOf(1); if (f < 0) return 0; const s = [b[f]]; let made = 0;
  for (let i = f + 1; i < 512; i++) if (mv(i + X)) s.push(b[i]); else if (b[i] !== b[i - 1]) return -1;
  for (let n = 16; n < s.length; n++) { if ((s[n - 16] ^ s[n - 13] ^ s[n - 12] ^ s[n - 11] ^ 1) !== s[n]) return -1; made++; }
  return made;
}
// one X (mod 512) for all rows of shift 8 to 15 of a log: { ok: rows that fit at the best X, n, bits, X, share: how many of the 512 X fit all }
function fit(R, mask = MASK) { const Q = R.filter((r) => r.sh >= 8 && r.bits.includes(1)); let best = { ok: -1 }, share = 0; for (let X = 0; X < 512; X++) { let ok = 0, bits = 0; for (const r of Q) { const a = at(r, X, mask); if (a >= 0) { ok++; bits += a; } } if (ok === Q.length) share++; const s = ok === Q.length ? slow(R, X, mask).ok : 0; if (ok > best.ok || (ok === best.ok && s > best.s)) best = { ok, bits, X, s }; } return { ...best, n: Q.length, share }; }
// psx-spx's timer, a start value of its own for every row
function timer(r) { const R = 0x20000 >> r.sh, k = r.st + 4, b = r.bits, f = b.indexOf(1); if (f < 0) return true; T: for (let T = 0; T < R; T++) { for (let i = f + 1; i < 512; i++) if (b[i] !== b[i - 1] && Math.floor((T - k * i) / R) === Math.floor((T - k * (i + 1)) / R)) continue T; return true; } return false; }
// the slower rows (shift 5 to 7) with the same counter: it is known mod 512 only, so 1 in 8, 4 or 2 places is left free
function slow(R, X, mask = MASK) { let ok = 0, n = 0; for (const r of R) if (r.sh >= 5 && r.sh < 8 && r.bits.includes(1)) { n++; for (let k = 0; k < 8; k++) if (at(r, X + 512 * k, mask) >= 0) { ok++; break; } } return { ok, n }; }
module.exports = { slow, rows, at, fit, timer, MASK, FREE };
if (require.main === module) { const E = require('../engine.js').as('spu'); for (const p of E.logs('spu-noise')) { const R = rows(E.text(p)), a = fit(R), b = fit(R, FREE); console.log(E.unitOf(p).padEnd(8), 'one counter: ' + a.ok + '/' + a.n, 'X ' + a.X, 'X that fit all: ' + a.share, 'bits ' + a.bits, 'slow', JSON.stringify(slow(R, a.X)), '| old table ' + b.ok + '/' + b.n, '| timer, free phase ' + R.filter((r) => r.sh >= 8 && timer(r)).length); } }
