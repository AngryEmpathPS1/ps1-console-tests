'use strict';
// The laws of how long a primitive takes, as the page prints them, and nothing fitted. D = CPU cycles from the last word's store to GPUSTAT bit 26, lone, in the blanking, fastest start.
const lg = (d) => (d ? Math.floor(Math.log2(Math.abs(d))) : 0);
// pixels of a line on each of its rows, in drawing order (finding 66: a tie goes to the next row, up or down)
function runs(dx, dy) { dx = Math.abs(dx); dy = Math.abs(dy); const o = []; if (dy >= dx) return Array(dy + 1).fill(1); let last = null; for (let k = 0; k <= dx; k++) { const y = Math.floor((k * dy) / dx + 0.5 + 1e-9); if (y !== last) { o.push(0); last = y; } o[o.length - 1]++; } return o; }
// a new-GPU copy's row, by the pixels of a 128-pixel block (measured widths only)
const BLOCK = { 4: 24, 8: 29, 16: 39, 32: 59, 48: 75, 64: 92, 96: 127, 128: 162 };
const NEW = {
  // one row of a flat rectangle: pairs are made one a cycle from 20 on; a 32-pixel block's write is asked for when its last pixel is made, the rest at the row's end; a write takes a cycle for four pixels, the first starts 2 later
  row1(w) { let free = 0; for (let k = 0; k * 32 < w; k++) { const n = Math.min(32, w - 32 * k), ask = 20 + ((32 * k + n) >> 1); free = Math.max(ask, free) + (k ? 0 : 2) + (n >> 2); } return free; },
  rowF(w) { const p = w >> 1; return Math.max(4.5, 4 + p / 2, 2 + p); },
  flat(w, h) { return NEW.row1(w) + (h - 1) * NEW.rowF(w); },
  cached(w, h) { return NEW.flat(w, h) - 2; },
  clear(w, h) { return 15 + h * (1 + (w >> 1)); },
  semi(w, h) { const p = w >> 1; return h * (7 + p + 3.5 * (w >> 4)) + Math.min(24, 17 + p); },
  fill(w, h) { return 16 + h * (5 + ((w + 15) >> 4)); },
copy(w, h) { w += w & 1; let r = -2; for (let x = 0; x < w; x += 128) { const n = Math.min(128, w - x); r += (n <= 32 ? Math.ceil(19 + 1.25 * n) : Math.ceil(22 + (35 * n) / 32)) + 2; } return 3 + h * r; }, // a 128-pixel block at a time; 33-47 pixels not measured
  line(dx, dy) { const r = runs(dx, dy); if (r.length === 1) { let free = 0; const w = r[0]; for (let k = 0; k * 32 < w; k++) { const n = Math.min(32, w - 32 * k), ask = 26 + 32 * k + n; free = Math.max(ask, free) + (k ? 0 : 2) + (n >> 2); } return free; } return 27 + r[0] + Math.max(r.slice(1).reduce((a, n) => a + 2 + 2 * n, 0), 4.5 * (r.length - 1)) + (Math.min(32, r[r.length - 1]) >> 2); },
};
const OLD = {
  flat(w, h) { return 10 + h * (6 + (w >> 1)); },
  semi(w, h) { return 10 + h * (6 + Math.ceil(1.5 * w)); },
  fill(w, h) { return 10 + h * (7 + ((w + 15) >> 4)); },
  copy(w, h) { w += w & 1; return 2 + h * (1.5 * w + 13 * Math.ceil(w / 128) - 2); },
  line(dx, dy) { const r = runs(dx, dy); return 23 + r[0] + r.slice(1).reduce((a, n) => a + Math.max(6 + n, 1 + 2 * n), 0); },
};
module.exports = { NEW, OLD, lg, runs };
