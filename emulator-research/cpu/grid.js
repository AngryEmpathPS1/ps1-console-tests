'use strict';
// scores a pair grid against cputime.js. node grid.js <test> [how many pairs to show]
const E = require('./engine.js'), { run } = require('./cputime.js');
const T2 = (d) => ({ k: 'io', t2: 1, dst: d, b64: 'T', src: [d] }), N = { k: 'nop' };
const st = (b, r) => ({ k: 'st', blk: b >> 10, b64: b >> 6, src: [r] }), ld = (b, r) => ({ k: 'ram', b64: b >> 6, dst: r, src: [r] }), io = (b, r) => ({ k: 'io', b64: b, dst: r, src: [r] }), spu = (r) => ({ k: 'spu', b64: 'S', dst: r, src: [r] });
const warm = (k, r) => [N, st(0x40, 8), st(0x44, 8), st(0x440, 8), st(0x8040, 8), st(0x40, 8), { k: 'spad', sps: 1, src: [8] }, { k: 'sio', b64: 'T', src: [] }, ld(0x80, r), ld(0x8080, r), ld(0x81, r), { k: 'spad', dst: r, src: [r] }, io('I', r), spu(r), { k: 'mul', src: [8, 9], lat: 7 }, { k: 'mf', w: 13, src: [] }][k];
const ext = (k, r) => [N, ld(0x82, r), ld(0x83, r), st(0x42, 8), ld(0x81, r), ld(0x81, r), st(0x41, 8), st(0x41, 8), { k: 'mul', src: [8, 9], lat: 37 }, { k: 'mf', w: 13, src: [] }, { k: 'mt', src: [8] }, null, null, null, { k: 'mt', src: [8] }, { k: 'spad', dst: r, src: [r] }][k];
const dep = (k) => [N, { k: 'alu', src: [12, 12], w: 13 }, ld(0x80, 12), io('I', 12), spu(12), { k: 'spad', dst: 12, src: [12] }, st(0x40, 12), { k: 'mul', src: [8, 9], lat: 7 }, null, null, null, null, null, null, null, null][k];
const G = { 'pair-warm': [warm, 0], 'pair-cold': [warm, 1], 'pair-ext': [ext, 0], 'pair-cext': [ext, 1], 'pair-dep': [dep, 0], 'pair-cdep': [dep, 1] };
const prog = (g, x, y, a, b, c) => { const X = g(x, 12), Y = g(y, 13); if (!X || !Y) return null; const P = [T2(2)]; for (let i = 0; i < a; i++) P.push(N); P.push(X); for (let i = 0; i < b; i++) P.push(N); P.push(Y); for (let i = 0; i < c; i++) P.push(N); P.push(T2(3), N, { k: 'nop', src: [31] }, N); return P; };
module.exports = { G, prog };
if (require.main === module) {
  const t = process.argv[2], [g, cold] = G[t], log = E.logs(t).find((p) => /7001/.test(p)); let p, n = 0, ok = 0; const D = {};
  for (const L of E.text(log).split('\n')) { let m; if ((m = /^P (\d+) (\d+)/.exec(L))) { p = [+m[1], +m[2]]; continue; } if (!L.startsWith('A ') || !g(p[0], 12) || !g(p[1], 13)) continue; const v = L.split(' ').slice(1).map(Number);
    for (let c = 0; c < 7; c++) { const o = run(prog(g, p[0], p[1], v[0], v[1], c), () => !!cold), e = v[2 + c] - (o[1] - o[0]); n++; if (!e) ok++; else { const d = (D[p.join(' ')] ??= { n: 0, ex: [] }); d.n++; d.ex.push('a' + v[0] + 'b' + v[1] + 'c' + c + ':' + v[2 + c] + '(' + (e > 0 ? '+' : '') + e + ')'); } } }
  console.log(t, ok, 'of', n); for (const [k, d] of Object.entries(D).sort((a, b) => b[1].n - a[1].n).slice(0, +process.argv[3] || 0)) console.log(k, d.n, d.ex.slice(0, 12).join(' '));
}
