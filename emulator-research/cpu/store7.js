'use strict';
// refresh-store7's 14 sequences by cputime.js's rules (finding 67): node store7.js
const { run } = require('./cputime.js'); const N = { k: 'nop' }, T = (d) => ({ k: 'io', t2: 1, dst: d, b64: 'T', src: [d] }), st = (o) => ({ k: 'st', blk: 0, b64: o >> 6, src: [0] }), ld = (o, r) => ({ k: 'ram', b64: o >> 6, dst: r, src: [r] }), W = { k: 'nop', w: 10, src: [0, 0] }, sp = { k: 'spad', sps: 1, src: [0] }, spl = { k: 'spad', dst: 13, src: [13] };
const C = { E0: [st(0), T(10), st(8), ld(8, 10)], E1: [st(0), T(10), st(8), N, ld(8, 10)], F0: [st(0), T(10), st(8), ld(8, 13)], F1: [st(0), T(10), st(8), N, ld(8, 13)], G0: [st(0), T(10), st(8), W, N, ld(8, 13)], G1: [st(0), T(10), st(8), N, W, N, ld(8, 13)],
  H0: [st(0), T(10), N, ld(0, 10)], H1: [st(0), T(10), N, N, ld(0, 10)], J0: [st(0), T(10), N, ld(0, 13)], J1: [st(0), T(10), N, N, ld(0, 13)], K0: [T(10), st(8), ld(8, 13)], K1: [T(10), st(8), N, ld(8, 13)], S0: [st(0), T(10), sp, spl], S1: [st(0), T(10), sp, N, spl] };
const says = {}; for (const [k, P] of Object.entries(C)) { const o = run([T(9), ...P, T(12)]); says[k] = o[o.length - 1] - o[0]; }
module.exports = { says };
if (require.main === module) console.log(JSON.stringify(says));
