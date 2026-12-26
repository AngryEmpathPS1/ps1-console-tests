'use strict';
// hwtests/spu-reverb-in: the impulse through the voice, its volume and the reverb's input filter, the four written lines of the work area (vIIR 7FFFh, vLIN = vRIN = 8000h)
const X = require('./reverb.js');
function rows(t) { const out = []; let c = null, line = null; for (const l of t.split(/\r?\n/)) { let m; if ((m = /^IMPULSE (\d)/.exec(l))) { c = { n: +m[1], ring: [], lines: {}, sync: null }; out.push(c); line = 'ring'; } else if (/^\S/.test(l)) { c = null; } else if (c && (m = /^  (m[LR]\w+) /.exec(l))) { line = m[1]; c.lines[line] = []; } else if (c && /^ {4}/.test(l)) for (const q of l.matchAll(/([0-9a-f]+):([0-9a-f]{4})/g)) (line === 'ring' ? c.ring : c.lines[line]).push(X.s16(parseInt(q[2], 16))); } return out; }
const memo = {};
function response(ph, one) { const k = ph + ',' + one; if (memo[k]) return memo[k]; const inp = Array(110).fill(0); [-1, 4261, 20091, 4205].forEach((v, i) => { inp[50 + i] = (v * 0x7FFE) >> 15; }); const o = []; let h = 0; for (let n = 40 + ph; n < 110; n += 2) { let a = 0; for (let i = 0; i < 39; i++) a += (X.FIR[i] * (inp[n - i] || 0)) >> 14; const x = X.cl((X.cl(a >> 1) * -32768 >> 14) >> 1); h = X.cl((Math.floor(x * 32767 / 16384) + (one ? h >> 14 : 0)) >> 1); o.push(h); } return (memo[k] = o); }
function fit(w, one) { let best = 0; for (const ph of [0, 1]) { const o = response(ph, one); for (let s = 0; s + w.length <= o.length; s++) { let ok = 0; w.forEach((v, i) => { if (o[s + i] === v) ok++; }); best = Math.max(best, ok); } } return best; }
function score(t) { let ok = 0, n = 0, ok1 = 0; for (const c of rows(t)) for (const k in c.lines) { n += c.lines[k].length; ok += fit(c.lines[k], 0); ok1 += fit(c.lines[k], 1); } return { ok, n, ok1 }; }
module.exports = { rows, score, response };
