'use strict';
// finding M59's clock on hwtests/mdec-racedma: 8 mono blocks or 2 (short ones: 4) macroblocks behind 0 or 1 mono blocks, fed by DMA0 and taken by DMA1. The blocks are made again as main.cpp makes them. node racedma.js
// A place of the output is read row by row, 64 cycles a row, a pair of places of the block every 2 cycles: columns 0 and 1 from the top down, then 2 and 3 ... The block after is written into the same buffer in the order of its places: place p is there
// from start + pace * p cycles behind the reading's begin on. What is read is the new block's if it is there when the reading of its pair begins, else the old one's.
const M = require('./mdec.js'), C = require('./color.js'), E = require('./engine.js');
const KIND = ['dense', 'mid', 'short'], half = (kind, id) => { let s = Math.imul(1000003, id + 1) >>> 0; const rnd = () => { s = (Math.imul(s, 1103515245) + 12345) >>> 0; return (s >>> 16) & 0x7fff; }; rnd(); const h = [(rnd() % 160 - 80) & 0x3ff];
  if (kind === 0) for (let k = 0; k < 62; k++) h.push((rnd() % 20 - 10) & 0x3ff); if (kind === 1) for (let k = 0; k < 30; k++) h.push(((k % 4 === 1 ? 1 : k % 4 === 2 ? 2 : 0) << 10) | ((rnd() % 30 - 15) & 0x3ff)); if (kind === 2) for (let k = 0; k < 6; k++) h.push((5 << 10) | ((rnd() % 60 - 30) & 0x3ff)); h.push(0xfe00); return h; };
const CO = {}, co = (kind, id) => (CO[kind + ' ' + id] ??= M.block(half(kind, id), 0).c);
// the 64 bytes (signed) of one place: from = the block in the buffer when the reading begins, next = the one written into it meanwhile (null: none)
let COL = false, FIRST = null;   // FIRST: another begin for the first place of a command of dense blocks (Cr, or the first mono block)
function place(from, next, start, pace) { if (!next) return M.idct(from).map((v) => M.mono(v) - 128); const out = [];
  for (let y = 0; y < 8; y++) { const v = from.map((c, p) => { const t = 64 * y + (COL ? (p & 7) * 8 + (p >> 3) : 2 * (((p & 7) >> 1) * 8 + (p >> 3))); return t >= start + pace * p ? next[p] : c; }); out.push(...M.idct(v).slice(y * 8, y * 8 + 8).map((q) => M.mono(q) - 128)); } return out; }
function words(t) { const g = {}; for (const m of t.matchAll(/^N (\d) (\w+) (\d+) w (\d+): ([0-9a-f ]+?)\s*$/gm)) (g[[m[1], m[2], m[3]]] ??= []).push(...m[5].split(' ').map((h) => parseInt(h, 16))); return g; }
// the words of a command by the rule: [[place, row, word]] in the order of RAM behind DMA1 (finding M60)
function make(N, kind, depth, start, pace, race = true) { const n = depth === 8 ? 8 : kind === 2 ? 24 : 12, ids = Array.from({ length: n }, (_, i) => 20 + i), buf = [N ? co(0, 0) : null, co(kind, 20 + n - 1)], out = []; let count = N, cr, cb;
  const see = (i, which) => { const nx = ids[i + 1]; return place(buf[which], race && ((i + 1) & 1) === which && nx !== undefined ? co(kind, nx) : null, i === 0 && kind === 0 && FIRST !== null ? FIRST : start, pace); };
  if (depth === 8) { ids.forEach((id, i) => { buf[i & 1] = co(kind, id); const s = see(i, count & 1); count = (count + 1) & 3; for (let w = 0; w < 16; w++) out.push([i, w >> 1, [0, 1, 2, 3].reduce((a, k) => a + (s[4 * w + k] + 128) * 2 ** (8 * k), 0)]); }); return out; }
  for (let m = 0; m < 2; m++) { const q4 = []; for (let k = 0; k < 6; k++) { const i = 6 * m + k; buf[i & 1] = co(kind, ids[i]); if (k === 0) { cr = see(i, count & 1); continue; } if (k === 1) { cb = see(i, (count & 1) ^ 1); continue; }
      const Y = see(i, count & 1), q = count, b = []; count = (count + 1) & 3; for (let y = 0; y < 8; y++) for (let x = 0; x < 8; x++) { const h = ((y >> 1) + (q >> 1) * 4) * 8 + (x >> 1) + (q & 1) * 4, p = C.px(Y[y * 8 + x], cb[h], cr[h], depth); if (depth === 24) b.push(...p); else { const v = p[0] | p[1] << 5 | p[2] << 10; b.push(v & 255, v >> 8); } }
      const w = []; for (let j = 0; j < b.length; j += 4) w.push((b[j] | b[j + 1] << 8 | b[j + 2] << 16 | b[j + 3] << 24) >>> 0); q4.push(w); }
    const r = q4[0].length / 8; for (const h of [0, 2]) for (let y = 0; y < 8; y++) for (const k of [h, h + 1]) for (let j = 0; j < r; j++) out.push([4 * m + k, y, q4[k][y * r + j]]); }
  return out; }
// score(text, part, start | 'none' | 'col') -> [words, wrong]; part: mono = places 2 to 7 of the 8 mono blocks behind one block (the clock was fitted on them), ends = places 1 and 8, colour = both macroblocks of mid and short, the second of dense,
//   dense1 = the first macroblock of dense, even = everything behind no block. none: no race; col: one column after the other instead of pairs, begun at 14
const G = new Map();
function score(t, part, start) { if (!G.has(t)) G.set(t, words(t)); const g = G.get(t), r = [0, 0], N = part === 'even' ? 0 : 1; COL = start === 'col';
  for (let kind = 0; kind < 3; kind++) for (const depth of [8, 24, 15]) { const got = g[[N, KIND[kind], depth]]; make(N, kind, depth, start === 'none' ? 0 : COL ? 14 : +start, 4, start !== 'none').forEach(([pl, , v], i) => {
    const p = N === 0 ? 'even' : depth === 8 ? (pl > 0 && pl < 7 ? 'mono' : 'ends') : kind === 0 && pl < 4 ? 'dense1' : 'colour'; if (p === part) { r[0]++; r[1] += v !== got[i]; } }); }
  COL = false; return r; }
// score with the first place of the dense commands begun at `first`, all others at 14
function first(t, part, at) { FIRST = +at; try { return score(t, part, 14); } finally { FIRST = null; } }
// every go of the dense commands behind one block, by its hash (the test prints only that for goes 1 to 3): begins from `lo` to `hi` of the first place, all others at 14, that give the hash -> { "8 0": [begins], ... }
const HS = {}, hashes = (depth) => (HS[depth] ??= Array.from({ length: 80 }, (_, b) => { FIRST = b; const w = make(1, 0, depth, 14, 4); FIRST = null; let h = 2166136261; for (const [, , v] of w) { h = Math.imul(h ^ v, 16777619) >>> 0; h ^= h >>> 13; } return (h >>> 0).toString(16).padStart(8, '0'); }));
function begins(t) { const o = {}; for (const m of t.matchAll(/^N 1 dense (\d+) go (\d) in \d+ hash (\w+)/gm)) o[m[1] + ' ' + m[2]] = hashes(+m[1]).flatMap((h, b) => (h === m[3] ? [b] : [])); return o; }
// how many different printings the goes of a case have in one log; which: dense = the dense colour commands behind one block, rest = all others; the most of any case
function goes(t, which) { const h = {}; for (const m of t.matchAll(/^(N \d \w+ \d+) go \d in \d+ hash (\w+)/gm)) if (/^N 1 dense (24|15)/.test(m[1]) === (which === 'dense')) (h[m[1]] ??= new Set()).add(m[2]); return Math.max(...Object.values(h).map((x) => x.size)); }
module.exports = { words, make, score, first, begins, goes, KIND };
if (require.main === module) for (const p of E.logs('mdec-racedma')) { const t = E.text(p); console.log(p); for (const part of ['even', 'mono', 'ends', 'colour', 'dense1']) console.log('  ' + part, ['none', 'col', 12, 13, 14, 16, 17].map((s) => s + ': ' + score(t, part, s).reverse().join(' of ')).join(' | ')); console.log('  the first place of dense commands: ' + Object.entries(begins(t)).map(([k, v]) => k + ': ' + (v.length ? v[0] + '-' + v[v.length - 1] : 'none')).join(', ')); }
