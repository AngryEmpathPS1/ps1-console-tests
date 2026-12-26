'use strict';
// A GPU's drawing from rules only (the page's findings on drawing), no timing. Used to replay fuzz-gpu's 2,048 random programs against the consoles' pixel hashes.
// O names one rule to change (ablation); 'old' is the SCPH-1000 / 1001's GPU.
const s11 = (v) => (v << 21) >> 21;
const DITHER = [[-4, 0, -3, 1], [2, -2, 3, -1], [-3, 1, -4, 0], [3, -1, 2, -2]];
const B32 = 4294967296n;
class Gpu {
  constructor(O = {}) { this.O = O; this.v = new Uint16Array(1024 * 512); this.e1 = 0; this.tw = 0; this.x0 = this.y0 = 0; this.x1 = 1023; this.y1 = 511; this.ox = this.oy = 0; this.mask = 0; this.pal = new Uint16Array(256); this.palAt = -1; this.palDeep = 0; }
  // the palette's copy in the chip: read again when a textured command names another palette (or, unless O.palNoDepth, when only the depth grew)
  palette(clut) { const d = (this.e1 >> 7) & 3; const O = this.O; if (d >= 2) return; if (O.palNone || clut !== this.palAt || (!O.palNoDepth && d > this.palDeep)) { const n = d ? 256 : 16, y = ((clut >> 6) & 511) << 10, x = (clut & 63) << 4; for (let i = 0; i < n; i++) this.pal[i] = this.v[y | ((x + i) & 1023)]; this.palAt = clut; this.palDeep = d; } }
  // ---- one pixel: blend, mask
  put(x, y, c, semi, tex) { // c: 15-bit colour, bit 15 = the texel's
    const O = this.O; if (x < this.x0 || x > this.x1 || y < this.y0 || y > this.y1) return;
    const i = ((y & 511) << 10) | (x & 1023), d = this.v[i]; if ((this.mask & 2) && (d & 0x8000)) return;
    let o = c;
    if (semi && (!tex || (c & 0x8000))) {
      const m = (this.e1 >> 5) & 3; let r = 0;
      for (let k = 0; k < 15; k += 5) { const b = (d >> k) & 31, f = (c >> k) & 31; let q = m === 0 ? (O.halfEach ? (b >> 1) + (f >> 1) : (b + f) >> 1) : m === 1 ? b + f : m === 2 ? b - f : b + (f >> 2); q = q < 0 ? 0 : q > 31 ? 31 : q; r |= q << k; }
      o = r | (tex && !O.semiMask0 ? c & 0x8000 : 0);
    }
    if (O.texMaskLost) o &= 0x7FFF;
    this.v[i] = o | ((this.mask & 1) << 15);
  }
  dith(v, x, y, on) { if (on) v += DITHER[y & 3][x & 3]; v >>= 3; return v < 0 ? 0 : v > 31 ? 31 : v; }
  win(u) { const w = this.tw, m = (w & 31) << 3; return (u & ~m & 255) | (((w >> 10) & 31) << 3 & m); }
  texel(u, v, clut, done) {
    const w = this.tw, my = ((w >> 5) & 31) << 3, ay = ((w >> 15) & 31) << 3; if (!done) u = this.win(u); v = (v & ~my & 255) | (ay & my);
    const px = (this.e1 & 15) << 6, py = (this.e1 & 16) << 4, d = (this.e1 >> 7) & 3, row = ((py + v) & 511) << 10;
    if (d >= 2) return this.v[row | ((px + u) & 1023)];
    const t = this.v[row | ((px + (d ? u >> 1 : u >> 2)) & 1023)], n = d ? (t >> ((u & 1) << 3)) & 255 : (t >> ((u & 3) << 2)) & 15;
    return this.pal[n];
  }
  // a textured pixel: texel x colour, 80h = 1.0
  shade(t, r, g, b, x, y, raw, dit) { if (raw) return t; const O = this.O, f = (tx, c) => { if (this.O.old) c &= 0xF8; let p = (tx * c) >> 4; return O.ditherOff5 ? this.dith(p & ~7, x, y, dit) : this.dith(p, x, y, dit); }; return f(t & 31, r) | (f((t >> 5) & 31, g) << 5) | (f((t >> 10) & 31, b) << 10) | (t & 0x8000); }
  // ---- triangle
  tri(P, k) { // P: 3 points {x,y,r,g,b,u,v}; k: {g,t,semi,raw,clut}
    const O = this.O; let c = 0;
    if (P[1].x <= P[0].x) c = P[2].x <= P[1].x ? 2 : 1; else if (P[2].x < P[0].x) c = 2;
    const core = P[O.core0 ? 0 : c], V = [...P]; const sw = (i, j) => { const t = V[i]; V[i] = V[j]; V[j] = t; };
    if (V[2].y < V[1].y) sw(1, 2); if (V[1].y < V[0].y) sw(0, 1); if (V[2].y < V[1].y) sw(1, 2);
    const [A, B, C] = V; if (A.y === C.y) return 'flat';
    const xs = P.map((p) => p.x), dx = Math.max(...xs) - Math.min(...xs); if (!O.big && (dx >= 1024 || C.y - A.y >= 512)) return 'big';
    const [p, q, s] = O.sortedGrad ? V : P, is = (f, h) => (q[f] - p[f]) * (s[h] - q[h]) - (s[f] - q[f]) * (q[h] - p[h]);
    const den = is('x', 'y'); if (!den) return 'line';
    const F = O.frac || 12, grad = (f) => { const D = BigInt(den), one = 1n << BigInt(F); let gx = BigInt(is(f, 'y')) * one, gy = BigInt((q.x - p.x) * (s[f] - q[f]) - (s.x - q.x) * (q[f] - p[f])) * one; gx /= D; gy /= D; const h = O.noHalf ? 0 : 1 << (F - 1); return [(core[f] << F) + h, Number(gx), Number(gy)]; };
    const G = {}; if (k.g) for (const f of 'rgb') G[f] = grad(f); if (k.t) for (const f of 'uv') G[f] = grad(f);
    const at = (f, x, y) => { const [b, gx, gy] = G[f]; return ((b + gx * (x - core.x) + gy * (y - core.y)) >> F) & 255; };
    const step = (dx, dy) => { let n = BigInt(dx) * B32; const d = BigInt(dy); if (!O.edgeTrunc) { if (n < 0n) n -= d - 1n; if (n > 0n) n += d - 1n; } return n / d; };
    const fx = (x) => BigInt(x) * B32 + B32 - (O.edgeRound ? 2147483648n : O.noHair ? 0n : 2048n);
    const long = step(C.x - A.x, C.y - A.y); const dit = (this.e1 >> 9) & 1 && (k.g || (k.t && !k.raw)) || (O.flatDither && (this.e1 >> 9) & 1);
    // the short edges are followed from the end nearer to the core vertex: down from it, or up from it
    const row = (y) => { // left and right bound at row y
      if (O.exact) { const c = (p, q) => { const n = (q.x - p.x) * (y - p.y), d = q.y - p.y; return p.x + Math.ceil(n / d); }; return [c(A, C), y < B.y ? c(A, B) : c(B, C)]; }
      const e0 = fx(A.x) + long * BigInt(y - A.y); let e1;
      if (y < B.y) { const st = step(B.x - A.x, B.y - A.y); e1 = O.oneWay || core === A ? fx(A.x) + st * BigInt(y - A.y) : fx(B.x) + st * BigInt(y - B.y); }
      else { const st = step(C.x - B.x, C.y - B.y); e1 = O.oneWay || core !== C ? fx(B.x) + st * BigInt(y - B.y) : fx(C.x) + st * BigInt(y - C.y); }
      return [Number(e0 >> 32n), Number(e1 >> 32n)]; };
    const st0 = B.y === A.y ? null : step(B.x - A.x, B.y - A.y), right = st0 === null ? B.x > A.x : st0 > long;
    let n = 0;
    for (let y = A.y; y < C.y; y++) {
      const [a, b] = row(y); let l = right ? a : b, r = right ? b : a; const yy = s11(y); if (yy < this.y0 || yy > this.y1) continue;
      if (O.rightIn) r++; if (O.topLeftOut) { l++; }
      for (let x = Math.max(l, -1024); x < r; x++) { const xx = s11(x); if (xx < this.x0 || xx > this.x1) continue; n++; this.pix(xx, yy, k, G, at, x, y, P[0], dit); }
    }
    return n;
  }
  pix(xx, yy, k, G, at, x, y, p0, dit) {
    const r = k.g ? at('r', x, y) : p0.r, g = k.g ? at('g', x, y) : p0.g, b = k.g ? at('b', x, y) : p0.b;
    if (k.t) { const t = this.texel(at('u', x, y), at('v', x, y), k.clut); if (t === 0 && !this.O.zeroDrawn) return; this.put(xx, yy, this.shade(t, r, g, b, xx, yy, k.raw, dit), k.semi, 1); }
    else this.put(xx, yy, this.dith(r, xx, yy, dit) | (this.dith(g, xx, yy, dit) << 5) | (this.dith(b, xx, yy, dit) << 10), k.semi, 0);
  }
  // ---- line
  line(a, b, k) {
    const O = this.O, dx = Math.abs(b.x - a.x), dy = Math.abs(b.y - a.y), n = Math.max(dx, dy); if (dx >= 1024 || dy >= 512) return; if (a.x >= b.x && n && !O.noSwap) [a, b] = [b, a];
    const st = (d) => { if (!n) return 0n; let v = BigInt(d) * B32; const m = BigInt(n); if (v < 0n) v -= m - 1n; if (v > 0n) v += m - 1n; return v / m; };
    const sx = st(b.x - a.x), sy = st(b.y - a.y); let X = BigInt(a.x) * B32 + 2147483648n - (O.lineNoBias ? 0n : 1024n), Y = BigInt(a.y) * B32 + 2147483648n - (sy < 0n && !O.lineNoBias ? 1024n : 0n);
    const cs = (f) => (n ? Math.trunc(((b[f] - a[f]) * 4096) / n) : 0), C = 'rgb'.split('').map((f) => [(a[f] << 12) | 2048, k.g ? cs(f) : 0]); const dit = (this.e1 >> 9) & 1 && !(O.flatLineNoDither && !k.g);
    for (let i = 0; i <= n; i++) { const x = s11(Number(X >> 32n) & 2047), y = s11(Number(Y >> 32n) & 2047); const [r, g, bl] = C.map((c) => c[0] >> 12); this.put(x, y, this.dith(r, x, y, dit) | (this.dith(g, x, y, dit) << 5) | (this.dith(bl, x, y, dit) << 10), k.semi, 0); X += sx; Y += sy; for (const c of C) c[0] += c[1]; }
  }
  // ---- rectangle
  rect(x, y, w, h, u, v, c, k) {
    const O = this.O, fx = (this.e1 >> 12) & 1 && !O.old, fy = (this.e1 >> 13) & 1 && !O.old; if (fx && !O.flipNoOdd) u |= 1; const dit = O.rectDither && (this.e1 >> 9) & 1;
    for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) { const xx = s11(x) + i, yy = s11(y) + j; if (xx < this.x0 || xx > this.x1 || yy < this.y0 || yy > this.y1) continue;
      if (k.t) { let U = this.win((fx ? u - i : u + i) & 255); if ((i & 1) && !O.pairFree && !fx) { const a = this.win((u + i - 1) & 255), m = [15, 7, 3, 3][(this.e1 >> 7) & 3]; U = (a & m) === m ? a : a + 1; } const t = this.texel(U, (fy ? v - j : v + j) & 255, k.clut, 1); if (t === 0 && !O.zeroDrawn) continue; this.put(xx, yy, this.shade(t, c & 255, (c >> 8) & 255, (c >> 16) & 255, xx, yy, k.raw, dit), k.semi, 1); }
      else this.put(xx, yy, this.dith(c & 255, xx, yy, dit) | (this.dith((c >> 8) & 255, xx, yy, dit) << 5) | (this.dith((c >> 16) & 255, xx, yy, dit) << 10), k.semi, 0); }
  }
  fill(c, x, y, w, h) { const O = this.O, half = O.old && (x & 15) === 15; const v = ((c >> 3) & 31) | (((c >> 11) & 31) << 5) | (((c >> 19) & 31) << 10); if (!O.fillAnyX) x &= O.psone ? 0x3F8 : 0x3F0; /* the PSone rounds X down to 8 */ y &= 511; w = ((w & 1023) + 15) & ~15; h &= 511; for (let j = 0; j < h; j++) for (let i = 0; i < w; i++) this.v[(((y + j) & 511) << 10) | ((x + i + (half && !(i & 1) ? 16 : 0)) & 1023)] = v; }
  raw(x, y, c) { const i = ((y & 511) << 10) | (x & 1023); if ((this.mask & 2) && (this.v[i] & 0x8000)) return; this.v[i] = c | ((this.mask & 1) << 15); }
  copy(sx, sy, dx, dy, w, h) { const O = this.O; w = ((w - 1) & 1023) + 1; h = ((h - 1) & 511) + 1; const N = O.copyWhole ? 1024 : O.copyPixel ? 1 : 128;
    for (let j = 0; j < h; j++) for (let i = 0; i < w; i += N) { const n = Math.min(N, w - i), T = []; for (let q = 0; q < n; q++) T.push(this.v[(((sy + j) & 511) << 10) | ((sx + i + q) & 1023)]); for (let q = 0; q < n; q++) this.raw(dx + i + q, dy + j, T[q]); } }
  // ---- a list of command words
  run(W) {
    let i = 0; const col = (w) => ({ r: w & 255, g: (w >> 8) & 255, b: (w >> 16) & 255 }), pos = (w) => ({ x: s11(w & 2047) + this.ox, y: s11((w >> 16) & 2047) + this.oy });
    while (i < W.length) {
      const w = W[i++] >>> 0, op = w >>> 24, top = op >> 5;
      if (op === 0xE1) this.e1 = w & 0x3FFF; else if (op === 0xE2) this.tw = w & 0xFFFFF; else if (op === 0xE3) { this.x0 = w & 1023; this.y0 = (w >> 10) & 511; } else if (op === 0xE4) { this.x1 = w & 1023; this.y1 = (w >> 10) & 511; }
      else if (op === 0xE5) { this.ox = s11(w & 2047); this.oy = s11((w >> 11) & 2047); } else if (op === 0xE6) this.mask = w & 3;
      else if (op === 2) { const a = W[i++], b = W[i++]; this.fill(w, a & 0xFFFF, a >>> 16, b & 0xFFFF, b >>> 16); }
      else if (top === 1) { const k = { g: (op >> 4) & 1, t: (op >> 2) & 1, semi: (op >> 1) & 1, raw: op & 1, clut: 0 }, n = op & 8 ? 4 : 3, P = []; let c = col(w);
        for (let j = 0; j < n; j++) { if (j && k.g) c = col(W[i++]); const p = { ...c, ...pos(W[i++]) }; if (k.t) { const t = W[i++] >>> 0; p.u = t & 255; p.v = (t >> 8) & 255; if (j === 0) k.clut = t >>> 16; if (j === 1) this.e1 = (this.e1 & ~0x1FF) | ((t >>> 16) & 0x1FF); } P.push(p); }
        if (k.t) this.palette(k.clut); if (k.raw && k.t) k.g = 0; this.tri(P.slice(0, 3), k); if (n === 4) { const Q = P.slice(1); if (!k.g) Object.assign(Q[0], col(w)); this.tri(Q, k); } }
      else if (top === 2) { const k = { g: (op >> 4) & 1, semi: (op >> 1) & 1 }; let a = { ...col(w), ...pos(W[i++]) }; const more = op & 8; for (;;) { let c = a; if (more && (W[i] & 0xF000F000) >>> 0 === 0x50005000) { i++; break; } if (k.g) c = col(W[i++]); const b = { r: c.r, g: c.g, b: c.b, ...pos(W[i++]) }; this.line(a, b, k); a = b; if (!more) break; } }
      else if (top === 3) { const k = { t: (op >> 2) & 1, semi: (op >> 1) & 1, raw: op & 1, clut: 0 }, p = pos(W[i++]); let u = 0, v = 0; if (k.t) { const t = W[i++] >>> 0; u = t & 255; v = (t >> 8) & 255; k.clut = t >>> 16; this.palette(k.clut); } const z = (op >> 3) & 3; let ww = [0, 1, 8, 16][z], h = ww; if (!z) { const s = W[i++] >>> 0; ww = s & 1023; h = (s >>> 16) & 511; } this.rect(p.x, p.y, ww, h, u, v, w, k); }
      else if (top === 4) { const s = W[i++] >>> 0, d = W[i++] >>> 0, z = W[i++] >>> 0; this.copy(s & 0xFFFF, s >>> 16, d & 0xFFFF, d >>> 16, z & 0xFFFF, z >>> 16); }
      else if (top === 5) { const d = W[i++] >>> 0, z = W[i++] >>> 0, ww = (((z & 0xFFFF) - 1) & 1023) + 1, h = (((z >>> 16) - 1) & 511) + 1; for (let n = 0; n < ww * h; n++) { const q = W[i + (n >> 1)] >>> 0; this.raw((d & 0xFFFF) + n % ww, (d >>> 16) + ((n / ww) | 0), n & 1 ? q >>> 16 : q & 0xFFFF); } i += (ww * h + 1) >> 1; }
    }
  }
}
// ---- fuzz-gpu's programs, rebuilt from its source's description (hwtests/fuzz-gpu/main.cpp, public)
let rng = 0; const rnd = () => { rng ^= rng << 13; rng ^= rng >>> 17; rng ^= rng << 5; return rng >>> 0; };
const col = () => (rnd() % 3 ? rnd() & 0xFFFFFF : 0x808080), clut = () => ((256 + (rnd() % 8)) << 6) | 32, page = () => { const a = (rnd() % 4) << 5; return 8 | a | ((rnd() % 3) << 7); };
let cx, cy, cs; const coord = () => { let x, y; if (rnd() % 8 === 0) { x = (rnd() % 512) - 200; y = (rnd() % 400) - 150; } else { x = cx + (rnd() % (cs * 2 + 1)) - cs; y = cy + (rnd() % (cs * 2 + 1)) - cs; } return (((y & 0x7FF) << 16) | (x & 0x7FF)) >>> 0; };
const bit = () => rnd() & 1;
function setup(id) { rng = Math.imul(0x9E3779B9, id + 1) | 0; rnd(); rnd(); const L = [0x02000000 | col(), 0, 0x01000100]; let x1 = 0, y1 = 0, x2 = 127, y2 = 127; if (rnd() % 4 === 0) { x1 = rnd() % 64; y1 = rnd() % 64; x2 = x1 + (rnd() % 128); y2 = y1 + (rnd() % 128); }
  const ox = bit() ? (rnd() % 65) - 32 : 0, oy = bit() ? (rnd() % 65) - 32 : 0; { const o = ORDER; let pg, d, e, f; if (o) { pg = page(); d = bit() << 9; e = bit() << 10; f = (rnd() % 8 === 0 ? rnd() & 3 : 0) << 12; } L.push((0xE1000000 | pg | d | e | f) >>> 0); }
  L.push((0xE2000000 | (rnd() % 5 === 0 ? rnd() & 0xFFFFF : 0)) >>> 0, (0xE3000000 | (y1 << 10) | x1) >>> 0, (0xE4000000 | (y2 << 10) | x2) >>> 0, (0xE5000000 | ((oy & 0x7FF) << 11) | (ox & 0x7FF)) >>> 0); L.push((0xE6000000 | (rnd() % 4 === 0 ? rnd() & 3 : 0)) >>> 0); return L; }
const ORDER = 1; const pt = (hi, lo) => ((hi << 16) | lo) >>> 0;
function program(id) { // -> { env: words, cmds: [words] }
  const env = setup(id), n = 1 + (rnd() % 6), cmds = [];
  for (let i = 0; i < n; i++) { cx = (rnd() % 160) - 16; cy = (rnd() % 160) - 16; cs = [8, 24, 64, 160][rnd() % 4]; const k = rnd() % 16, c = [];
    if (k < 8) { const q = bit(), g = bit(), t = bit(), s = bit(), r = bit(), op = 0x20 | (g << 4) | (q << 3) | (t << 2) | (s << 1) | (t ? r : 0); for (let j = 0; j < (q ? 4 : 3); j++) { if (j === 0) c.push(((op << 24) | col()) >>> 0); else if (g) c.push(col()); c.push(coord()); if (t) { const u = rnd() & 0xFFFF; c.push((u | (j === 0 ? clut() << 16 : j === 1 ? page() << 16 : 0)) >>> 0); } } }
    else if (k < 11) { const p = bit(), g = bit(), s = bit(), op = 0x40 | (g << 4) | (p << 3) | (s << 1), v = p ? 2 + (rnd() % 4) : 2; for (let j = 0; j < v; j++) { if (j === 0) c.push(((op << 24) | col()) >>> 0); else if (g) c.push(col()); c.push(coord()); } if (p) c.push(0x55555555); }
    else if (k < 14) { const z = rnd() & 3, t = bit(), s = bit(), r = bit(), op = 0x60 | (z << 3) | (t << 2) | (s << 1) | (t ? r : 0); c.push(((op << 24) | col()) >>> 0, coord()); if (t) { const u = rnd() & 0xFFFF; c.push((u | (clut() << 16)) >>> 0); } if (!z) { const h = rnd() % 64; c.push(pt(h, rnd() % 64)); } }
    else { const m = rnd() % 3, xy = () => { const y = rnd() % 128; return pt(y, rnd() % 128); }; if (m === 0) { c.push(0x02000000 | col()); c.push(xy()); const h = rnd() % 64; c.push(pt(h, rnd() % 64)); } else if (m === 1) { c.push(0x80000000, xy(), xy()); const h = 1 + (rnd() % 32); c.push(pt(h, 1 + (rnd() % 32))); } else { c.push(0xA0000000, xy(), 0x00040004); for (let j = 0; j < 8; j++) c.push(rnd()); } }
    cmds.push(c); }
  return { env, cmds };
}
function textures(G) { rng = 0x12345678; const up = (x, y, w, h, m, hi) => { for (let i = 0; i < (w * h) / 2; i++) { let q = rnd(); if (!(i % m)) q = hi ? q & 0xFFFF0000 : q & 0xFFFF; const X = x + ((i * 2) % w), Y = y + (((i * 2) / w) | 0); G.v[(Y << 10) | X] = q & 0xFFFF; G.v[(Y << 10) | (X + 1)] = q >>> 16; } }; up(512, 0, 256, 256, 11, 1); up(512, 256, 256, 8, 7, 0); }
function hashes(G) { const o = []; for (let b = 0; b < 8; b++) { let h = 2166136261; for (let y = b * 16; y < b * 16 + 16; y++) for (let x = 0; x < 128; x++) h = Math.imul(h ^ G.v[(y << 10) | x], 16777619); h >>>= 0; o.push(((h ^ (h >>> 16)) & 0xFFFF).toString(16).padStart(4, '0')); } return o; }
function all(O = {}, ids = 2048) { const G = new Gpu(O); textures(G); const R = []; for (let id = 0; id < ids; id++) { const p = program(id); G.mask = 0; if (!O.palLives) { G.palAt = -1; G.palDeep = 0; } /* GP0(01h) before each program */ G.run(p.env); for (const c of p.cmds) G.run(c); R.push(hashes(G)); } return R; }
module.exports = { Gpu, program, textures, hashes, all };
if (require.main === module) {
  const E = require('./engine.js'); const O = Object.fromEntries(process.argv.slice(2).map((a) => [a, true])); const R = {};
  for (const p of E.logs('fuzz-gpu')) { const u = E.unitOf(p), k = /^100/.test(u) ? 'old' : u === '101' ? 'psone' : 'new'; R[k] ??= all({ ...O, [k]: true }); let ok = 0, n = 0, bad = []; for (const m of E.text(p).matchAll(/^V (\d+) \d+((?: [0-9a-f]{4}){8})/gm)) { const h = m[2].trim().split(' '); let q = 1; h.forEach((x, i) => { n++; if (x === R[k][+m[1]][i]) ok++; else q = 0; }); if (!q) bad.push(+m[1]); } console.log(u.padEnd(8), p.split('/').pop(), ok + '/' + n, 'programs wrong', bad.length, bad.slice(0, 12).join(' ')); }
}
