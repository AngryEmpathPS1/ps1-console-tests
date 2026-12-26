'use strict';
// bus-coldret4 (a store at a cached line's end, a timer read at the next line's start, 10 cycles more on a loop's last lap) against cputime.js: node coldret.js
// The last lap: a cold function whose word 16 reads Timer 2, jr ra at 19, its slot in the next cold line; back in the caller at word B; X at 7, Timer 2 at 8 or 9, the branch at 10 or 12 (not taken now).
// The caller's words 0 to 11 are in the cache. Words 12 on are only there if an earlier lap got that far: with the branch at 12, not with the branch at 10.
const { run } = require('./cputime.js');
const N = (a, o = {}) => ({ k: 'nop', a, ...o }), T2 = (a, r) => ({ k: 'io', t2: 1, dst: r, src: [24, r], b64: 'T', a });
function time(s, x, B) {
  const F = 400, b = s === 2 ? 12 : 10, at = s === 1 ? 9 : 8, P = [];
  // the function is entered at word 0: 16 instructions of no-ops come first
  for (let i = 0; i < 16; i++) P.push(N(F + i)); P.push(T2(F + 16, 3), N(F + 17, { src: [31, 31], w: 31 }), N(F + 18, { src: [6, 0], w: 5 }), N(F + 19, { src: [31, 0], jmp: 1 }), N(F + 20, { w: 6, src: [0, 0] }));
  for (let i = B; i < 20; i++) P.push(i === 7 && x ? { k: 'st', blk: 1, b64: 'D', src: [15, 0], a: i } : i === at ? T2(i, 7) : i === b + 2 ? N(i, { src: [7, 3], w: 2 }) : N(i));
  const cold = (l) => l >= F / 4 || (l >= 3 && s !== 2) || l >= 4, o = run(P, cold); return o[1] - o[0];
}
module.exports = { time };
if (require.main === module) for (let s = 0; s < 3; s++) for (const x of [0, 1]) console.log(['r8b10', 'r9b10', 'r8b12'][s], x ? 'sw' : '--', [6, 7, 8].map((B) => time(s, x, B)).join(' '));
