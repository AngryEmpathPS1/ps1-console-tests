'use strict';
// Readers for tests whose rows need more than a regular expression: (text, recipe, {p, unit}) -> [{ v, line, src }]. Node runs check.js with these, so nothing here knows the page.
const at = (L, i, v) => ({ v, line: i + 1, src: L[i].trim().slice(0, 160) });
const CALC = {}; module.exports = CALC;
// grep: 1 if a line matches, else 0 (sum over the logs = how many logs)
CALC.grep = (t, r) => { const re = new RegExp(r.a[0]), L = t.split('\n'), i = L.findIndex((x) => re.test(x)); return [i < 0 ? { v: 0 } : at(L, i, 1)]; };
// spu-capfrac2: how far a one-sample hold of transfer type a[0] moves the next turn of SPUSTAT bit 11 (Timer 2 / 8, modulo 256 samples): the differences of the T rows of that type
CALC.capstep = (t, r) => { const L = t.split('\n'), P = []; L.forEach((x, i) => { const m = /^T (\d) (\d) \d (\d+)/.exec(x); if (m && m[1] === r.a[0]) P.push([+m[3], i]); }); const out = []; for (let k = 1; k < P.length; k++) { let d = P[k][0] - P[k - 1][0]; if (d > 12288) d -= 24576; if (d < -12288) d += 24576; out.push(at(L, P[k][1], d)); } return out; };
// at-com0, at-com0b: a cell by COM_DELAY's low half and column name, per turn (64 turns)
const comTable = (t) => { const L = t.split('\n'), h = L.findIndex((x) => /^COM_DELAY /.test(x)), names = L[h].trim().split(/\s+/).slice(1), C = []; for (let i = h + 1; i < L.length; i++) { const m = /^([0-9A-F]{8}) +([\d ]+)$/.exec(L[i].trim()); if (m) m[2].trim().split(/\s+/).forEach((v, k) => C.push({ com: parseInt(m[1], 16), col: names[k], v: +v, i })); } return { L, C }; };
CALC.turn = (t, r) => { const { L, C } = comTable(t), c = C.find((x) => x.com === parseInt(r.a[0], 16) && x.col === r.a[1]); return c ? [at(L, c.i, c.v / 64)] : []; };
// the rule: a turn lasts as long as at 00031125h, or 16 + COM0 cycles if that is more. a[0] 'n' cells tried, 'ok' cells within 0.1 of a cycle, 'off' the distances
CALC.turnrule = (t, r) => { const { C } = comTable(t), nat = Object.fromEntries(C.filter((x) => x.com === 0x31125).map((x) => [x.col, x.v / 64])), R = C.filter((x) => x.com !== 0x31125).map((x) => Math.abs(x.v / 64 - Math.max(nat[x.col], 16 + (x.com & 15)))); return r.a[0] === 'n' ? [{ v: R.length }] : r.a[0] === 'ok' ? [{ v: R.filter((d) => d <= 0.1).length }] : R.map((v) => ({ v })); };
// bus-float2: row [F, X] and the G-th column; min of 'min..max'
const GS = [0, 1, 2, 3, 4, 6, 8, 10, 12, 14];
const floatRows = (t) => t.split('\n').map((x, i) => { const m = /^ +S F(\d+) X (\w+) +(.*)$/.exec(x); return m && { F: +m[1], X: m[2], v: m[3].trim().split(/\s+/).map((y) => parseInt(y, 10)), i, x }; }).filter(Boolean);
CALC.float = (t, r) => { const R = floatRows(t).find((x) => x.F === r.a[0] && x.X === r.a[1]); return R ? [{ v: R.v[GS.indexOf(r.a[2])], line: R.i + 1, src: R.x.trim() }] : []; };
CALC.floatrule = (t, r) => { const R = floatRows(t), base = (X) => R.find((x) => x.F === 1 && x.X === X).v; let n = 0, ok = 0; for (const x of R) if (x.F > 1) x.v.forEach((v, k) => { n++; const c = { none: 0, lcd: 19, scd: 17, sco: 17, skr: 17 }[x.X]; if (v === (c ? Math.max(base(x.X)[k], c + x.F) : base(x.X)[k])) ok++; }); return [{ v: r.a[0] === 'n' ? n : ok }]; };
// exp1-trains: cycles a store of the train with this id
CALC.train = (t, r) => { const L = t.split('\n'), i = L.findIndex((x) => new RegExp('^ *' + r.a[0] + ' s[bhw] ').test(x)); if (i < 0) return []; const m = /(\d+) +([\d.]+)$/.exec(L[i].trim()); return [at(L, i, r.a[1] === 'all' ? +m[1] : +m[2])]; };
// state-peek: how many of a list of registers hold the usual value
// memctrl: 1 if the record's nine words hold this pair of 1F801018h and 1F801020h
CALC.pair = (t, r) => { const w = t.trim().split(/\s+/).slice(1), L = t.split('\n'); return [w[6] === r.a[0] && w[8] === r.a[1] ? at(L, 0, 1) : { v: 0 }]; };
// cartcap: between which cycles, counted on the cartridge's clock from its first look, GPUSTAT bit 31 went from 0 to 1, taken modulo two lines (a[0] 'lo' or 'hi'). From the first six changes it saw: a change lies between the look that saw it and the look before, which is 528 cycles earlier; bit 31 changes once a line of 3,413 video clocks
CALC.edge = (t, r) => { const L = t.split('\n'), i = L.findIndex((x) => /GPUSTAT first \w+; bit 31 changed/.test(x)); if (i < 0) return []; const m = /GPUSTAT first (\w)\w+; bit 31 changed \d+ times, first at ([\d ]+)/.exec(L[i]), T = 3413 * 33.8688 / 53.693175, one = parseInt(m[1], 16) >= 8 ? 1 : 0; const e = m[2].trim().split(' ').slice(0, 6).map((x, k) => +x - (k + one) * T); return [at(L, i, Math.round(r.a[0] === 'lo' ? Math.max(...e) - 528 : Math.min(...e)))]; };
