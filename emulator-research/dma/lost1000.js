'use strict';
// The one SCPH-1000 (one log a test): the CPU feeds the MDEC, and one input word of every 32 never reaches the decoder. score(p) for p = 0..31: mdec-color's three sweeps that ran, and mdec-step24's picture, decoded with the words at place p of every 32 left out.
const E = require('./engine.js'), M = require('./mdec.js'), C = require('./color.js'), D = require('./decoded.js');
const flat = {}; const lev = (dc) => (flat[dc & 1023] ??= M.idct(M.block([dc & 1023, 0xfe00], 0).c)[0]), lv = (dc) => M.mono(lev(dc)) - 128;
function color(p, t = E.text(E.logs('mdec-color', { units: ['1000'] })[0])) { const L = t.split('\n'), out = []; let ran = 0, s = null;
  L.forEach((l) => { let m; if (/STALLED/.test(l)) ran = 1; if (/skipped/.test(l)) ran = 0; if ((m = /^C([RB]) 24 Y=(-?\d+) C[br]=0 ([RG])$/.exec(l.trim()))) { s = ran ? m : null; } if (s && (m = /^\s+(-?\d+):([0-9a-f]{256})/.exec(l))) { const yd = +s[2], ch = 'RGB'.indexOf(s[3]); const w = []; for (let i = 0; i < 1024; i++) for (let b = 0; b < 6; b++) w.push(b === 0 ? -512 + i : b === 1 ? 0 : yd); const k = p < 0 ? w : w.filter((_, n) => n % 32 !== p);
    for (let j = 0; j < 128; j++) { const mb = +m[1] + 512 + j; if (mb >= 992) continue; const q = k.slice(mb * 6, mb * 6 + 6); out.push([parseInt(m[2].slice(j * 2, j * 2 + 2), 16), C.px(lv(q[2]), lv(q[1]), lv(q[0]), 24)[ch]]); } } });
  return out; }
function step(p) { const iw = [], ow = []; for (const l of E.text(E.logs('mdec-step24', { units: ['1000'] })[0]).split('\n')) { let m; if ((m = /MDEC_DATA <- 0x([0-9a-f]{8})/.exec(l))) iw.push(parseInt(m[1], 16)); if ((m = /MDEC_DATA -> 0x([0-9a-f]{8})/.exec(l))) ow.push(parseInt(m[1], 16)); }
  const w = p < 0 ? iw : iw.filter((_, n) => n % 32 !== p), o = D.picture(w.flatMap((x) => [x & 65535, x >>> 16]), ow.length * 4), r = []; ow.forEach((x, n) => { if (n % 48 === 16 || n % 48 === 40) return; for (let b = 0; b < 4; b++) r.push([(x >>> (8 * b)) & 255, o[n * 4 + b]]); }); r.iw = iw.length; return r; }
const bad = (r) => r.filter((x) => x[0] !== x[1]).length;
module.exports = { color, step, bad };
if (require.main === module) for (let p = -1; p < 32; p++) { const c = color(p), s = step(p); console.log(p, 'color', bad(c) + '/' + c.length, 'step24', bad(s) + '/' + s.length, 'in', s.iw); }
