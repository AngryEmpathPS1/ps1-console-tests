'use strict';
// How long a sprite that fetches its texels takes, as finding 77 prints it: rows made pair by pair, and VRAM used by one thing at a time (a cache line's fetch, or the write of up to 32 pixels).
const E16 = { 4: 16, 8: 8, 15: 4 }, CLUT = { 4: 24, 8: 271, 15: 0 };
// w, h; bits; drawn: false = every texel 0000h; from: first drawn column; u: start column of the texture; hit(row, line): is this cache line cached; clut: cycles of the palette's load
function sprite(w, h, bits, { hit = () => false, clut = 0, drawn = true, from = 0, u = 0 } = {}) {
  const e = E16[bits]; let t = 14 + clut, bus = -1e9, end = 0, lastW = -1; const wait = [];
  const writes = (until) => { while (wait.length && Math.max(wait[0].ask, bus) < until) { const b = wait.shift(); bus = lastW === b.r ? Math.max(Math.max(b.ask, bus) + ((b.n + 2) >> 2) - 2, b.ask + 2 + (b.n >> 2)) : Math.max(b.ask, bus) + 4 + (b.n >> 2); lastW = b.r; end = bus; } };
  for (let r = 0; r < h; r++) { t += 1; let n = 0, col = 0, first = drawn, hits = false;
    for (let x = 0; x < w; x += 2) { const two = Math.min(2, w - x);
      if (x === 0 || (u + x) % e === 0) { if (hit(r, Math.floor((u + x) / e))) hits = true; else { writes(t); bus = (bus > t ? bus + (hits ? 1 : 0) : t) + 8; t = bus; lastW = -1; hits = false; } }
      if (first) { t += 1; first = false; }
      if (two === 2) t += 1;
      if (drawn && x + two > from) n += two - Math.max(0, from - x); col += two;
      if (col === 32 || x + two >= w) { if (n) wait.push({ ask: t + 2, n, r }); n = col = 0; } } }
  writes(Infinity); return drawn ? end - 2 : t + 1;
}
const oldSprite = (w, h, bits, { clut = 0, u = 0, lines = Infinity, hit = () => false } = {}) => { const e = E16[bits]; let F = 0; for (let l = Math.floor(u / e); l < Math.ceil((u + w) / e); l++) if (!hit(0, l)) F++; const c = hit(0, Math.floor(u / e)); return 10 - (c ? 1 : 0) + clut + h * ((c ? 6 : 1) + (w >> 1) + 13 * F); };
module.exports = { sprite, oldSprite, CLUT };
