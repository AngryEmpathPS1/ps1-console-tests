// hwtests/spu-noisegrid: the samples on which the noise register moves (T lines) and on which slow attacks step (E lines), read in one run off voice 1's capture ring, 1,024 samples a line, sample 0 at ring index 0.
// ONE counter N, N = i + X at sample i of a line: a tick where N is a multiple of 2^(14 - shift), tick k moves the register if MASK[step] has bit k mod 8 (noise.js); an attack of shift s, P = 2^(s - 11), steps where N mod P = P / 2.
// noise and env are fitted apart: the X (mod 512) that fit all of a log's T lines, and all of its E lines. If one counter does both, the two are the same number.
const { MASK } = require('./noise.js');
function lines(text) { return [...text.matchAll(/^([TE]) (\d+)(?: (\d))? :((?: \d+)*) = (\d+)\s*$/gm)].map((m) => ({ k: m[1], a: +m[2], st: +(m[3] || 0), at: m[4].trim().split(/\s+/).map(Number), n: +m[5] })); }
function due(r, N) {
  if (r.k === 'E') { const P = 2 ** (r.a - 11); return N % P === P / 2; }
  if (r.a === 15) return ((MASK[r.st] >> (2 * N % 8)) | (MASK[r.st] >> ((2 * N + 1) % 8))) & 1;
  const g = 2 ** (14 - r.a); return N % g === 0 && (MASK[r.st] >> (N / g % 8)) & 1;
}
function fits(r, X) { const want = []; for (let i = 1; i < 1024; i++) if (due(r, i + X)) want.push(i); return want.length === r.n && r.at.every((x, j) => x === want[j]) && r.at.length === Math.min(12, r.n); }
function fit(text) {
  const R = lines(text), of = (k) => { const Q = R.filter((r) => r.k === k), xs = []; for (let X = 0; X < 512; X++) if (Q.length && Q.every((r) => fits(r, X))) xs.push(X); return { n: Q.length, xs }; };
  const T = of('T'), E = of('E'), X = T.xs.length === 1 ? T.xs[0] : -1; return { T, E, X, ok: X < 0 ? 0 : R.filter((r) => fits(r, X)).length, n: R.length };
}
module.exports = { lines, fit };
if (require.main === module) { const E = require('../engine.js').as('spu'); for (const p of E.logs('spu-noisegrid')) { const r = fit(E.text(p)); console.log(p, 'lines', r.ok + '/' + r.n, 'T', r.T.n, r.T.xs.join(), 'E', r.E.n, r.E.xs.join()); } }
