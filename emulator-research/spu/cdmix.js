'use strict';
// hwtests/spu-cdmix: the CD input's way into the reverb, from the rules (reverb.js's arithmetic): input = capture sample x volume >> 15, the FIR, the negated input, the IIR with vIIR 7FFFh.
const E = require('../engine.js').as('spu'), X = require('./reverb.js');
const cl = X.cl, s16 = X.s16, HIST = 0; // vIIR is 7FFFh here: the weight of the old value, 8000h - vIIR with bit 0 clear, is 0 (HIST 1 tries it as 1)
function rows(t) { const C = []; let c; for (const l of t.split('\n')) { let m; if ((m = /^C (\d+) (\w+) (\w+) (\w+) (\w+) (\d)/.exec(l))) { c = { k: +m[1], vl: s16(parseInt(m[2], 16)), vr: s16(parseInt(m[3], 16)), cnt: parseInt(m[4], 16), mat: m[5], half: +m[6], L: [], R: [], A: new Int32Array(2048) }; C.push(c); } else if (c && (m = /^([LRA]) \d+(?: (\d+))? : (.*)$/.exec(l))) { const v = m[3].trim().split(/\s+/).map((x) => s16(parseInt(x, 16))); if (m[1] === 'A') v.forEach((x, i) => { c.A[+m[2] + i] = x; }); else c[m[1]] = v; } } return C; }
function side(ring, vol, vfn) { // the area's successive values for the steps the ring half covers, for either phase
    const inp = ring.map((x) => vfn(x, vol)), out = [];
    for (const ph of [0, 1]) { const o = []; let h = 0; for (let n = 38 + ph; n < 256; n += 2) { let a = 0; for (let i = 0; i < 39; i++) a += (X.FIR[i] * inp[n - i]) >> 14; const x = cl(cl(a >> 1) * -32768 >> 14 >> 1), v = cl((Math.floor(x * 32767 / 16384) + (HIST ? h >> 14 : 0)) >> 1); o.push(v); h = v; } out.push(o); }
    return out;
}
const VF = { rule: (x, v) => (x * v) >> 15, none: (x) => x, exact15round: (x, v) => (x * v + 0x4000) >> 15, by14: (x, v) => ((x * v) >> 14) >> 1, by7FFF: (x, v) => Math.trunc(x * v / 32768) };
function find(o, A, base) { let b = { ok: 0 }; for (const w of o) for (let at = 0; at < 2048; at++) { let ok = 0; for (let i = 1; i < w.length; i++) if (A[(at + i) & 2047] === w[i]) ok++; if (ok > b.ok) b = { ok, n: w.length - 1, at, w }; } return b; }
function score(c, f = 'rule') { const L = find(side(c.L, c.vl, VF[f]), c.A), R = find(side(c.R, c.vr, VF[f]), c.A); return { L, R, zero: c.A.filter((x) => x).length }; }
module.exports = { find, side, rows, score, VF };
if (require.main === module) for (const p of E.logs('spu-cdmix')) { const C = rows(E.text(p)); console.log(E.unitOf(p), C.map((c) => { const s = score(c); return c.k + ':' + [s.L.ok, s.R.ok, s.L.n].join('/') + ' nz' + s.zero + ' amp' + Math.max(...c.L.map(Math.abs)); }).join(' ')); if (process.argv[2]) for (const f in VF) console.log('   ', f, C.slice(0, 5).map((c) => { const s = score(c, f); return s.L.ok + '/' + s.R.ok; }).join(' ')); }
