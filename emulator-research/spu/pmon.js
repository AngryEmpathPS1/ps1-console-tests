// hwtests/spu-pmon against the step rule. Each row times a chain of N silent blocks from Key On to its ENDX bit; samples predicted = the first sample at which the position reaches the end block's last halfword read.
// The modulator holds envelope 3FFFh (attack to 7FFFh, one decay step). node pmon.js
const V = require('./voice.js'); const g = V.gauss();
const out = (level, env = 0x3FFF) => (V.inter(g, 0, level, level, level, level) * env) >> 15;
function step(pitch, mod, o = {}) { let s = pitch; if (mod !== null) { s = ((((pitch << 16) >> 16) * ((mod & (o.mask ?? -2)) + 0x8000)) >> 15) & 0xFFFF; } return s > 0x3FFF ? o.clip ?? 0x3FFF : s; }
function rows(text) {
  const R = []; let sec = ''; for (const L of text.split('\n')) { let m; if ((m = /^([A-Z0-9]+):/.exec(L))) sec = m[1];
    if ((m = /^ pitch (\w+) N +(\d+): (\d+) (\d+)/.exec(L))) R.push({ sec, pitch: parseInt(m[1], 16), mod: null, N: +m[2], t: [+m[3], +m[4]], src: L });
    else if ((m = /^ level +(-?\d+) pitch (\w+) N +(\d+): (\d+) (\d+)/.exec(L))) R.push({ sec, level: +m[1], pitch: parseInt(m[2], 16), mod: out(+m[1]), N: +m[3], t: [+m[4], +m[5]], src: L }); } return R; }
// residual in samples of the time measured, for each timing: measured - predicted
const resid = (r, o) => { const s = step(r.pitch, r.mod, o); const want = Math.ceil((r.N * 28 + 16) * 4096 / s); return r.t.map((t) => t === 0 ? NaN : t / 768 - want); };
module.exports = { out, step, rows, resid };
if (require.main === module) { const E = require('../engine.js').as('spu'); for (const p of E.logs('spu-pmon')) { const R = rows(E.text(p)); const f = (o) => { const a = R.flatMap((r) => resid(r, o)).filter((x) => !Number.isNaN(x)); return Math.min(...a).toFixed(2) + ' .. ' + Math.max(...a).toFixed(2); }; console.log(E.unitOf(p), R.length, 'rows; residual', f({}), ' clip 4000h', f({ clip: 0x4000 }), ' bit 0 kept', f({ mask: -1 }), p); if (process.argv[2]) R.forEach((r) => { const q = resid(r, {}); if (Math.abs(q[0] - 7) > 3 || r.t[0] === 0) console.log(r.src, q.map((x) => x.toFixed(1)).join(' '), step(r.pitch, r.mod)); }); } }
