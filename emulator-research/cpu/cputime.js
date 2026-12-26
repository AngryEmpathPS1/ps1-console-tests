'use strict';
// The time of straight R3000A code in the PlayStation, warm (every word in the instruction cache) or cold (every line a miss): the rules of findings 53 and 54 as a program.
// run(P, cold) -> the cycle at which each marked read samples its register. P is a list of instructions { k, src, dst, w, blk, b64, lat, t2, jmp, a }:
//   k     nop (anything that runs in the ALU, and branches), ram / io / spu (a load from main RAM, from a register on the CPU's chip, from an SPU register), st (a store to RAM), sio (a store to a register
//         on the chip), spad (scratchpad load; sps: 1 = store), mul (multiply or divide, lat 7, 10, 14 or 37), mf (mfhi, mflo), mt (mthi, mtlo)
//   src   the register numbers in the rs and rt fields; dst the register a load writes (0: none); w the register anything else writes
//   blk   address >> 10 of a RAM store; b64 address >> 6 (or any name of the 64-byte block); unc: 1 a load through KSEG1; t2 marks a read of Timer 2; jmp a taken branch; a the word address of the instruction when it isn't its place in P
//   cold(line) says whether a line is not in the cache
// Four stages: fetch, RD, ALU, MEM. Then the bus: reads, the four-deep store queue, the line fill. Refresh is left out. No code of any emulator is in here.
const LEN = { io: 4, ram: 6, spu: 19 };
// AFTER[a][b]: a cycle of kind b starts no sooner than this many cycles behind the START of one of kind a
const AFTER = { ram: { st: 5, sio: 4, fill: 7 }, io: { st: 2, sio: 2, fill: 4 }, spu: { spu: 21, st: 17, sio: 19, fill: 19 }, sio: { st: 2, sio: 2, ram: 2, io: 2, spu: 2, fill: 4 }, fill: { ram: 6, io: 5, spu: 5, st: 6, sio: 5 } };
// off: '9' in it leaves rule 9 of finding 54 out, 'q' the places of finding 53's rule 8, to see what the rule is worth;
// 'u' lets a read through KSEG1 pass the stores to on-chip registers;
// 'r' puts a rule in that the page doesn't have: once four stores have waited, one goes before the next waiting read
function run(P, cold = () => false, dbg = 0, off = process.env.OFF || '') {
  const n = P.length, out = [], q = [], A = P.map((x, i) => (x.a === undefined ? i : x.a)), ln = (i) => A[i] >> 2, ft = []; let rd = null, wait = null, W = null, mulEnd = -99, mulI = -99, mfw = -1, F = null, usehold = -1, will = false;
  const valid = {}; for (let i = 0; i < n; i++) valid[A[i]] = cold(ln(i)) ? -1 : 0; let seq = true, slot = -1, rel = -1, due = false, lastEnd = -99, jw = false;
  const RIGHT = off.includes('r'); let right = false; const gone = []; // stores on the bus that still keep their place in the queue: the cycle it comes free
  const taken = (t) => q.length + (off.includes('q') ? 0 : gone.filter((x) => t < x).length);
  const last = { ram: -99, io: -99, spu: -99, sio: -99, fill: -99 }; let f = 0, RD = -1, ALU = -1, MEM = -1; const say = typeof dbg === 'function' ? dbg : dbg ? (...a) => console.log(...a) : () => {};
  const gap = (k, t) => { for (const a in AFTER) if (AFTER[a][k] !== undefined && t < last[a] + AFTER[a][k]) return false; return true; };
  const own = (L) => q.some((w) => w.i < L.i && (w.b64 === L.b64 || (L.unc && w.k === 'sio' && !off.includes('u')))), filling = () => F && F.last === undefined;
  const isMem = (j) => P[j] && ft[j] !== undefined && (LEN[P[j].k] || ['st', 'sio', 'spad'].includes(P[j].k));
  const can = (L, t) => !(filling() && ((F.d <= L.a - L.keep && (F.ask >= 0 || will)) || (L.gives && L.a < F.d && t >= F.d))) && gap(L.k, t) && !own(L) && (!W || t >= (L.k === 'ram' ? W.e : W.e - 3));
  const start = (L, t) => { right = false; L.s = t; L.e = t + LEN[L.k]; last[L.k] = t; if (L.t2) out.push(t + 2); say(t, 'read', L.i, L.k); };
  const store = (t) => {
    if (!q.length) return; const w = q[0], run = W && t < W.e; if (t < w.req || !gap(w.k, t)) return;
    const join = w.k === 'st' && run && W.blk === w.blk && last.sio <= W.g && (w.req <= W.g + 2 || w.req < W.e - 3);
    // (a store that a load ahead of the fill waits for goes before the fill as well)
    if (filling() && !(F.bs < 0 && wait && !wait.gives && wait.a < F.d + wait.keep && own(wait)) && (F.bs >= 0 || (!(join && !(F.ask >= 0 && w.req > F.ask)) && (F.ask >= 0 || F.d < w.req || (will && w.req < t))))) return;
    if (wait && wait.a < w.req) return;
    if (wait && !join && wait.k === 'ram' && !right && !own(wait)) return;
    if (w.k === 'sio') { if (t >= (W ? W.e - 3 : -99)) { last.sio = t; q.shift(); if (w.req < t) gone.push(t + 3); say(t, 'sio', w.i); } return; }
    if (W && t < W.g + 2) return;
    if (join) { W.e += 2; W.g = t; if (w.req < t) gone.push(W.e - 1); q.shift(); say(t, 'joins', w.i, W.e); } else if (!run || t >= W.e - 3) { const s = run ? W.e : t; W = { blk: w.blk, g: s, s, e: s + 6 }; if (w.req < s) gone.push(s + 5); q.shift(); say(t, 'store', w.i, s, W.e); }
  };
  // a load that comes while a block of stores runs. gives: it comes with the block's start or last join, or the cycle after, and lets a missed line go first. keep: it goes before a line missed in the very cycle it came
  const arrive = (c, i, t) => {
    const L = { ...c, i, a: t, gives: false, keep: 0, second: isMem(i + 2) }, run = W && t < W.e, at = run ? Math.max(W.g, W.s) : 0, y = P[i + 2];
    if (off.includes('9')) { L.second = false; return L; }
    const behind = isMem(i + 1) || (y && ft[i + 2] !== undefined && y.src && c.dst && y.src.includes(c.dst));
    if (run && t <= at + 1) L.gives = !behind;
    if ((behind && (run || t < last.sio + 2)) || (run && t >= at + 3)) L.keep = 1;
    return L;
  };
  for (let t = 0; t < 3000; t++) {
    if (F && F.bs >= 0) { const k = t - F.bs - 2; if (k >= 0 && F.k0 + k < 4) { valid[F.l * 4 + F.k0 + k] = t; if (F.k0 + k === 3) { F.last = lastEnd = t; } } }
    const i = MEM, c = i >= 0 ? P[i] : null; let ok = !!c, use = 0; const names = (x) => x && rd && rd.dst && x.src && x.src.includes(rd.dst), load = c && LEN[c.k], mem = c && (load || c.k === 'st' || c.k === 'sio' || c.k === 'spad');
    if (c && rd) {
      const k = i - rd.i, onbus = rd.s === undefined || t < rd.e;
      if (mem && onbus) { ok = false; if (k === 1 && rd.s !== undefined) rd.held = 1; }
      if (mem && k === 1 && !onbus) { const lim = rd.e + ((names(P[i + 1]) && ft[i + 1] !== undefined) || names(c) ? 1 : 0); if (t < lim) ok = false; }
      if (k === 1 && !mem && c.w === rd.dst && rd.dst && (rd.s === undefined || t < rd.e + 1)) { ok = false; use = 1; }
      if (k > 1 && rd.dst && c.w === rd.dst && (rd.s === undefined || t < rd.e + 2)) { ok = false; use = 1; }
      if (k > 1 && names(c) && (rd.s === undefined || t < rd.e + (k === 2 || rd.held ? 2 : 3))) { ok = false; use = 1; }
    }
    // the two cycles behind a read's end: the pipeline stands, unless the instruction right behind the read is still here
    if (rd && rd.s !== undefined && !rd.done && t >= rd.e) { if (t === rd.e) rd.free = (i >= 0 && i - rd.i <= 1) || (i < 0 && ALU >= 0 && ALU - rd.i === 1); if (rd.free || t >= rd.e + 2) rd.done = 1; else ok = false; }
    will = F && F.ask < 0 && t > F.d && (ok || i < 0) && !(c && (c.k === 'st' || c.k === 'sio' || c.sps) && taken(t) >= 4);
    if (wait && right && q[0] && q[0].k === 'st' && q[0].req < t && W && t < W.e && !(F && F.last === undefined)) { const b = q.length; store(t); if (q.length < b) right = false; }
    else if (wait && can(wait, t)) { start(wait, t); wait = null; }
    if (use && i === mulI + 1 && t < mulEnd) mulEnd++;
    if (!(ok && load && q.length && !own({ ...c, i }) && !filling() && (q[0].k === 'sio' || (W && t < W.e && t >= W.e - 3) || t === last.sio + 2))) store(t);
    if (ok && (c.k === 'st' || c.k === 'sio' || c.sps) && taken(t) >= 4) ok = false;
    if (ok) {
      say(t, i, c.k); if (c.k === 'st' || c.k === 'sio') { q.push({ ...c, i, req: t }); if (RIGHT && q.length >= 4) right = true; }
      if (load) { rd = arrive(c, i, t); if (can(rd, t)) start(rd, t); else wait = rd; }
      if (c.k === 'spad' && !c.sps && rd) rd.dst = 0;   // a scratchpad load is the newest load now
      if (c.k === 'mul') { mulEnd = Math.max(t, i + 1 < n && ft[i + 1] === undefined ? 1e6 : 0) + (c.lat || 7); mulI = i; }
    }
    store(t);
    // the fill
    if (use && rd.s !== undefined) usehold = t + 2;
    if (F && F.bs < 0 && F.ask >= 0 && t >= F.ask + 2 && t >= usehold && gap('fill', t) && !(W && t < W.e + 2) && !(wait && wait.a < F.d + wait.keep && !wait.gives)) { F.bs = t; right = false; last.fill = t - F.k0; say(t, 'fill', F.l, F.k0); }
    if (F && F.ask < 0 && t > F.d && (ok || i < 0 || (wait && wait.gives && wait.a < F.d))) F.ask = t;
    // the pipeline moves up
    if (ok) MEM = -1;
    if (MEM < 0 && ALU >= 0) { const a = P[ALU]; let go = true; if (a.k === 'mf' && t + 1 < mulEnd && !(t + 1 === mulEnd - 1 && mfw !== ALU)) { go = false; mfw = ALU; } if (ALU === slot && t < rel) go = false; if (go) { MEM = ALU; ALU = -1; } }
    if (ALU < 0) { ALU = RD; RD = -1; }
    if (F && F.last !== undefined && F.last < t) F = null;
    // the fetch
    if (RD < 0 && f < n) {
      const v = valid[A[f]] ?? (cold(ln(f)) ? -1 : 0); if (!seq && F) jw = true;
      if (!seq && (F || (jw && t < lastEnd + 2))) { /* the line the jump left is still coming in */ }
      else if (v >= 0) {
        if (!seq || due) rel = t + 1; due = false; seq = true; jw = false; if (f > 0 && P[f - 1].jmp) { seq = false; slot = f; rel = 1e6; }
        ft[f] = t; if (mulI === f - 1 && f > 0 && mulEnd > 5e5) mulEnd = t + 2 + (P[mulI].lat || 7); RD = f++;
      } else if (!F) {
        // a load that was waiting before the miss keeps its turn if the second instruction behind it is a load or store as well
        if (wait && wait.a < t && wait.second) wait.gives = false;
        F = { d: t, k0: A[f] & 3, l: ln(f), ask: -1, bs: -1 }; say(t, 'miss', f); if (!seq) due = true; seq = true; jw = false;
      }
    }
    if (f >= n && RD < 0 && ALU < 0 && MEM < 0 && !wait) break;
  }
  return out;
}
module.exports = { run };
