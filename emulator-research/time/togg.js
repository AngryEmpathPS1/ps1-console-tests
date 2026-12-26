'use strict';
// Findings 9, 55, 61 and 62 as code: the place of HBlank's two edges and of bit 31's change in a line, from the display range, the width and the mode. compare(t, unit): t1-toggle's rows against it.
// video clocks a CPU cycle: 65/41 on NTSC boards (an SCPH-1000, 1001 or 5501 is off by less than 30 millionths), 432/275 on the PAL unit
const DIV = { 256: 10, 320: 8, 368: 7, 512: 5, 640: 4 };
const round4 = (w) => (w === 1 ? 4 : (w + 2) & ~3); // the width in dots, psx-spx's formula; a single dot makes 4
function edges(pal, width, x1, x2, old) { // in video clocks from the line's start: tick = HBlank begins, end = HBlank ends, change = bit 31; null: no tick
  const d = DIV[width], L = pal ? 3405 : 3412.5, per = Math.floor(L / d), k = old ? 4 : 5; if (x1 === x2 || x2 >= L || x1 >= L) return null;
  const a = Math.floor(x1 / d); let w = Math.floor(x2 / d) - a; if (w < 0) w += per; w = round4(w); if (!w) return null;
  return { range: w * d, tick: ((a + w + k) % per) * d, end: ((a + k) % per) * d, change: L - 1.5 }; }
function delta(pal, width, x1, x2, old, palUnit) { const e = edges(pal, width, x1, x2, old); return e && (e.change - e.tick) * (palUnit ? 275 / 432 : 41 / 65); } // cycles from the tick to the next change
function rows(t) { const out = []; t.split('\n').forEach((l, i) => { const m = /^ +(NTSC|PAL) +(\d+) +([0-9A-F]+)h\.\.([0-9A-F]+)h.*mean ([\d.]+), median (-?\d+).*\((\d+) lines/.exec(l); if (m) out.push({ i, pal: m[1] === 'PAL', w: +m[2], x1: parseInt(m[3], 16), x2: parseInt(m[4], 16), mean: +m[5], med: +m[6], n: +m[7], l }); }); return out; }
function compare(t, unit) { const old = (unit === "1000" || unit === "1001"); return rows(t).map((r) => ({ ...r, rule: delta(r.pal, r.w, r.x1, r.x2, old, unit === '7502') })); }
module.exports = { edges, delta, compare, round4, DIV };
if (require.main === module) { const E = require('./engine.js'); const S = {}; for (const p of E.logs('t1-toggle')) for (const r of compare(E.text(p), E.unitOf(p))) { const u = ["1000", "1001"].includes(E.unitOf(p)) ? 'old' : E.unitOf(p) === '7502' ? '7502' : 'new', k = u + (r.pal ? ' PAL ' : ' NTSC ') + r.w + ' ' + r.x1.toString(16) + '..' + r.x2.toString(16);
    const e = r.rule === null ? (r.n ? 'TICKS' : 'none, ok') : r.n === 0 ? 'NONE' : r.rule > 1000 ? r.med - r.rule : r.mean - r.rule; (S[k] ??= { rule: r.rule, e: [] }).e.push(e); }
  for (const k in S) console.log(k.padEnd(24), String(S[k].rule?.toFixed(2)).padEnd(9), S[k].rule > 1000 ? 'median' : 'mean  ', typeof S[k].e[0] === 'string' ? [...new Set(S[k].e)].join() : Math.min(...S[k].e).toFixed(2) + ' .. ' + Math.max(...S[k].e).toFixed(2)); }
