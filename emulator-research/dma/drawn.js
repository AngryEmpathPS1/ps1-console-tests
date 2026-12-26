'use strict';
// finding M59's rule on data it was not made from: hwtests/mdec-drawn, 24 runs of mono and colour commands drawn by a seed, no reset inside a run, the CPU moving every word; a hash of each row of each block that comes out. The blocks are made again
// as main.cpp makes them. Then its section P, a macroblock behind 0 to 2 extra blocks and padding. node drawn.js
// score(text) -> { 'mono even' | 'mono odd' | 'colour 0' | 'colour 2' | '15 bpp 0' | '15 bpp 2': [rows, right], left: { "8 bpp, n 5, b 4, y 7": rows of mono that are not right },
//   late: { "one Y1" ... "two Y4": rows of macroblocks behind an odd count: [rows, right by the rule without its race, right with a block's own later one for Y, Cr or Cb, neither], one | two = macroblocks in the command },
//   P: { K: rows of the second macroblock behind K extra blocks: [rows, right by the rule without its race, right with Y from the later block, neither] } }
const M = require('./mdec.js'), C = require('./color.js'), E = require('./engine.js'), { coeffs } = require('./oddbuf.js');
const WPB = { 4: 8, 8: 16, 24: 48, 15: 32 }, PX = new Map(), pic = (id) => { if (!PX.has(id)) PX.set(id, M.idct(coeffs(id, 0)).map((v) => M.mono(v) - 128)); return PX.get(id); };
const words = (b) => { const w = []; for (let i = 0; i < b.length; i += 4) w.push((b[i] | b[i + 1] << 8 | b[i + 2] << 16 | b[i + 3] << 24) >>> 0); return w; };
const hash = (w, y, depth) => { let h = 2166136261; w.forEach((v, x) => { const k = y * w.length + x; if (depth === 24 && (k === 16 || k === 40)) v &= 0xffff0000; h = Math.imul(h ^ v, 16777619) >>> 0; h ^= h >>> 13; }); return ((h ^ (h >>> 16)) & 0xffff).toString(16).padStart(4, '0'); };
const monoRow = (id, y, depth) => { const s = pic(id).slice(y * 8, y * 8 + 8).map((v) => v + 128); if (depth === 8) return words(s); const f = (v) => Math.min(15, (v + 8) >> 4); return words([0, 1, 2, 3].map((j) => f(s[2 * j]) | f(s[2 * j + 1]) << 4)); };
const colourBytes = (Y, cb, cr, y, q, depth) => { const b = []; for (let x = 0; x < 8; x++) { const i = ((y >> 1) + (q >> 1) * 4) * 8 + (x >> 1) + (q & 1) * 4, p = C.px(pic(Y)[y * 8 + x], pic(cb)[i], pic(cr)[i], depth); if (depth === 24) b.push(...p); else { const v = p[0] | p[1] << 5 | p[2] << 10; b.push(v & 255, v >> 8); } } return b; };
function draws(run) { let s = (777001 + 7919 * run) >>> 0; const d = (n) => { s = (Math.imul(s, 1103515245) + 12345) >>> 0; return ((s >>> 16) & 0x7fff) % n; }; d(9); const n = 4 + d(4), out = []; let id = 40; for (let c = 0; c < n; c++) { const col = d(3) === 0, depth = col ? [24, 15][d(2)] : [4, 8][d(2)], blocks = col ? 6 * (1 + d(2)) : 1 + d(5); out.push({ depth, blocks, id }); id += blocks; } return out; }
function score(t) {
  const got = {}, r = { left: {}, late: {}, P: {} }, add = (k, ok) => { const a = (r[k] ??= [0, 0]); a[0]++; a[1] += ok; }, buf = [null, null]; let count, place;
  for (const m of t.matchAll(/^D (\d+) c (\d+) (\d+) n (\d+) o (\d+) b (\d+): ([0-9a-f ]+?)\s*$/gm)) got[m[1] + ' ' + m[2] + ' ' + m[6]] = { depth: +m[3], n: +m[4], o: +m[5], h: m[7].split(' ') };
  // one command by the rule: calls out(depth, what the place shows, block by block)
  const command = (ids, colour, each) => { let cr, cb, b = 0; ids.forEach((id, i) => { buf[i & 1] = id; const next = ids[i + 1];
    if (!colour) { each({ b: b++, own: id, from: buf[count & 1], next, count }); count = (count + 1) & 3; return; }
    if (place === 0) each.cr = cr = [buf[count & 1], next]; else if (place === 1) each.cb = cb = [buf[count & 1 ^ 1], next]; else { each({ b: b++, own: id, from: buf[count & 1], next, count, cr: each.cr, cb: each.cb }); count = (count + 1) & 3; } place = (place + 1) % 6; }); };
  for (let run = 0; run < 24; run++) { count = 0; place = 0; draws(run).forEach((c, ci) => { const colour = c.depth > 8, ids = Array.from({ length: c.blocks }, (_, i) => c.id + i);
    command(ids, colour, (x) => { const g = got[run + ' ' + ci + ' ' + x.b]; if (!g || g.depth !== c.depth || g.n !== c.blocks || g.o !== WPB[c.depth] * (colour ? c.blocks / 6 * 4 : c.blocks)) throw Error('mdec-drawn: run ' + run + ' c ' + ci + ' b ' + x.b);
      for (let y = 0; y < 8; y++) { if (x.from === null) { add('unknown', 0); continue; }
        if (!colour) { const ok = hash(monoRow(x.from, y, c.depth), y, c.depth) === g.h[y]; const late = (x.count ^ x.b) & 1; add(late ? 'mono odd' : 'mono even', ok); if (late) add('mono own', hash(monoRow(x.own, y, c.depth), y, c.depth) === g.h[y]); if (!ok) { const k = c.depth + ' bpp, n ' + c.blocks + ', b ' + x.b + ', y ' + y; r.left[k] = (r.left[k] || 0) + 1; } continue; }
        const say = (Y, cb, cr, q) => hash(words(colourBytes(Y, cb, cr, y, q, c.depth)), y, c.depth) === g.h[y], ok = say(x.from, x.cb[0], x.cr[0], x.count);
        if (!(x.count & 1 ) === !(x.b & 1)) { const k = x.count ^ (x.b & 3); add('colour ' + k, ok); if (c.depth === 15) add('15 bpp ' + k, ok); if (k) add('colour own', say(x.from, x.cb[0], x.cr[0], x.b & 3)); }
        else { const k = (c.blocks > 6 ? 'two' : 'one') + ' ' + (x.b > 3 ? 'second ' : '') + 'Y' + ((x.b & 3) + 1), a = (r.late[k] ??= [0, 0, 0, 0]), any = [x.from, x.next].some((Y) => Y !== undefined && x.cb.some((B) => B !== undefined && x.cr.some((R) => R !== undefined && say(Y, B, R, x.count)))); a[0]++; a[ok ? 1 : any ? 2 : 3]++; } } }); }); }
  for (let K = 0; K < 3; K++) { count = 0; place = 0; const w = []; for (const m of t.matchAll(new RegExp('^P K ' + K + ' w \\d+: ([0-9a-f ]+?)\\s*$', 'gm'))) w.push(...m[1].split(' ').map((h) => parseInt(h, 16))); const byte = (i) => (w[i >> 2] >>> (8 * (i & 3))) & 255;
    const first = () => {}; command(Array.from({ length: 6 + K }, (_, i) => 20 + i), true, first); const p = (r.P[K] = [0, 0, 0, 0]), second = (x) => { for (let y = 0; y < 8; y++) { const fit = (Y, B, R) => colourBytes(Y, B, R, y, x.count, 24).every((v, i) => { const q = (y * 24 + i) >> 2; return ((q === 16 || q === 40) && (i & 3) < 2) || v === byte(x.b * 192 + y * 24 + i); }); p[0]++; p[fit(x.from, x.cb[0], x.cr[0]) ? 1 : x.next !== undefined && fit(x.next, x.cb[0], x.cr[0]) ? 2 : 3]++; } }; second.cr = first.cr; second.cb = first.cb; command(Array.from({ length: 6 }, (_, i) => 30 + i), true, second); }
  return r;
}
// one number of it: k = a key of score(), 'left' (mono rows not right that are the last row of block 5 of an 8 bpp command of five), 'left other', 'late' (all rows of macroblocks behind an odd count), 'late ends' (Y1 and Y4 of commands with one macroblock), 'P 1' ...; i = the place in its list
function pick(s, k, i) { const L5 = '8 bpp, n 5, b 4, y 7', sum = (a) => a.reduce((x, y) => x + y[i], 0);
  if (k === 'left') return s.left[L5] || 0; if (k === 'left other') return Object.keys(s.left).filter((x) => x !== L5).length; if (k === 'late') return sum(Object.values(s.late)); if (k === 'late ends') return s.late['one Y1'][i] + s.late['one Y4'][i];
  return k[0] === 'P' ? s.P[+k.slice(2)][i] : s[k][i]; }
module.exports = { score, pick };
if (require.main === module) for (const p of E.logs('mdec-drawn')) console.log(p + '\n' + JSON.stringify(score(E.text(p))));
