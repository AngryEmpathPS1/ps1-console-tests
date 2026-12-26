'use strict';
// The GTE's time rules (findings 10, 49, 65, 66 and 67) programmed once more, from the page's sentences alone, on top of the CPU chapter's textrules.js, which did the same for its findings 53 and 54 (w and c below).
// gtetime.js is the program the page's scores come from; this one is the check on the text. g = finding 65 (g1 to g4), r = 66, l = 10, m = 67 (m1, m2). node textrules.js: both programs against the SCPH-7001's logs.
// run(P, cold): the same input and output as cputime.js. The comments name the rule each line comes from (w = finding 53, c = finding 54).
const LONG = { io: 4, ram: 6, spu: 19 };   // w2
const T11 = { ram: { st: 5, sio: 4, ram: 6, io: 6, spu: 6, fill: 7 }, io: { st: 2, sio: 2, ram: 4, io: 4, spu: 4, fill: 4 }, spu: { st: 17, sio: 19, ram: 19, io: 19, spu: 21, fill: 19 }, sio: { st: 2, sio: 2, ram: 2, io: 2, spu: 2, fill: 4 }, fill: { ram: 6, io: 5, spu: 5, st: 6, sio: 5 } };   // w11 and c's table
function run(P, cold = () => false) {
  const adr = P.map((x, i) => x.a ?? i), inC = new Map(), out = [], when = {}, S = { F: 0, R: -1, A: -1, M: -1 }, got = P.map(() => -1), Q = [], busy = [];
  const has = (a, t) => (inC.has(a) ? inC.get(a) <= t : !cold(a >> 2)), access = (x) => x && (LONG[x.k] || x.k === 'st' || x.k === 'sio' || x.k === 'spad'), names = (x, r) => !!(x && r && x.src && x.src.includes(r));
  const seen = (i) => (i < P.length && got[i] >= 0 ? P[i] : null), gapOk = (k, t) => Object.entries(when).every(([a, s]) => !(T11[a][k] > t - s));
  let L = null, open = null, B = null, taken = 0, multi = -9, ready = -99, pend = 0, away = -1, miss = null, lineEnd = -99, regWait = -99, target = -1, late = false, tgot = -99;
  let gN = 0, end = -99, off = -1, came = -1, later = -99, wantNext = -1;   // the command: its length and the first cycle a waiter may be in MEM
  const first = (q, i) => P[q.i].b64 === P[i].b64 || (P[i].unc && P[q.i].k === 'sio') || P[i].u;       // finding 68's note on KSEG1; w10: the stores a read waits for
  const places = (t) => Q.length + busy.filter((x) => x > t).length;                       // w8
  const goesFirst = () => {                                                                 // c4, c9: does the open read go before the missed line?
    const r = open, d = miss.at; if (r.ask < d) return !(r.beside && r.ask <= r.mark + 1 && !near(r) && !access(seen(r.i + 2)));
    return r.ask === d && ((r.beside && (r.ask >= r.mark + 3 || near(r))) || (r.chip && near(r)));
  };
  const reads = (x, r) => names(x, r) || !!(x && r && ((x.names && x.names.includes(r)) || (x.src2 && x.src2.includes(r))));   // g4: a command's bits and CFC2's 2 are fields the load check looks at
  const near = (r) => access(seen(r.i + 1)) || reads(seen(r.i + 2), P[r.i].dst);
  const running = (t) => B && t < B.e, waitsForLine = (t) => miss && miss.end === undefined && (miss.asked >= 0 || miss.now === t);
  const mayRead = (t) => { const r = open, k = P[r.i].k;
    if (Q.some((q) => q.i < r.i && first(q, r.i)) || !gapOk(k, t) || (running(t) && t < (k === 'ram' ? B.e : B.e - 3))) return false;   // w10
    if (miss && miss.end === undefined && t >= miss.at && r.ask !== t && !goesFirst() && (waitsForLine(t) || r.ask < miss.at)) return false; if (miss && miss.end === undefined && r.ask > miss.at) return false; return true; };
  const read = (t) => { const x = P[open.i]; when[x.k] = t; L.s = t; L.e = t + LONG[x.k]; if (x.t2) out.push(t + 2); open = null; };
  const store = (t) => { const q = Q[0]; if (!q) return false; const x = P[q.i], join = x.k === 'st' && running(t) && B.blk === x.blk && !(when.sio > B.last) && (q.at <= B.last + 2 || q.at < B.e - 3);   // w9
    if (!gapOk(x.k, t) || (x.k === 'st' && B && t < B.last + 2) || (!join && running(t) && t < B.e - 3)) return false;
    if (miss && miss.end === undefined) {                                                   // c4, c8
      const own = open && goesFirst() && Q.some((z) => first(z, open.i));
      if (miss.s >= 0) return false; if (!own) { if (miss.asked >= 0 ? !(join && q.at <= miss.asked) : q.at > miss.at || (!join && miss.now === t && q.at < t)) return false; } }
    if (open && !join && !Q.some((z) => first(z, open.i)) && P[open.i].k === 'ram') return false;   // w10: a read that waits goes before the stores
    const waited = q.at < t; Q.shift(); 
    if (x.k === 'sio') { when.sio = t; if (waited) busy.push(t + 3); return true; }
    if (join) { B.e += 2; B.last = t; if (waited) busy.push(B.e - 1); } else { const s = running(t) ? B.e : t; B = { blk: x.blk, s, e: s + 6, last: s }; if (q.at < s) busy.push(s + 5); } return true; };
  for (let t = 0; t < 4000; t++) {
    const i = S.M, x = P[i]; let go = i >= 0, reg = false;
    if (miss && miss.s >= 0 && t === miss.s + 5 - (miss.a & 3)) { miss.end = lineEnd = t; }   // c3
    if (go && L) { const k = i - L.i, e = L.e ?? 1e9, r = L.over ? 0 : P[L.i].dst;
      if (access(x) && t < e) { go = false; if (k === 1 && L.e) L.held = true; }                // w3
      if (access(x) && k === 1 && t >= e && t < e + 1 && (names(x, r) || names(seen(i + 1), r))) { go = false; }
      if (r && k >= 2 && names(x, r) && t < e + (k === 2 || L.held ? 2 : 3)) { go = false; reg = true; }   // w5
      if (r && x.w === r && t < e + (k === 1 ? 1 : 2)) { go = false; reg = true; } }              // w6
    if (go && L) { const k = i - L.i, e = L.e ?? 1e9, r = L.over ? 0 : P[L.i].dst;
      if (P[L.i].c2 && t < e + 1) go = false;                                                    // l
      if (r && x.names && x.names.includes(r) && t < e + (k === 1 ? 1 : k === 2 || L.held ? 2 : 3)) { go = false; reg = true; }   // g4: a command's bits 16 to 20
      if (P[L.i].dst && k >= 2 && x.src2 && x.src2.includes(P[L.i].dst) && t < e + (k === 2 || L.held ? 2 : 3)) { go = false; reg = true; } }     // g4: CFC2's 2
    if (i >= 0 && x.gw) { if (came !== i) { came = i; if (x.rg) end = Math.max(end, t + 1) + 1; }                  // r
      if (t < end && (x.rg || off === i || t !== end - 1)) { if (miss && miss.end === t && off !== i) later = t + 4; off = i; go = false; }   // g1, g2, m2
      if (off === i && miss && miss.end === t) later = Math.max(later, t + 3);
      if (off === i && t < later) go = false; }
    if (L && L.e !== undefined && t === L.e) L.free = S.M === L.i + 1 || S.A === L.i + 1;         // w4
    if (L && L.e !== undefined && t >= L.e && t < L.e + 2 && !L.free) go = false;
    if (reg && L.s !== undefined) regWait = t; if (reg && multi === i - 1 && t < ready) ready++;  // w7
    taken = go && (x.k === 'st' || x.k === 'sio' || x.sps) && places(t) >= 4;
    const free = i < 0 || (go && !taken); if (miss && miss.asked < 0 && t > miss.at && free) miss.now = t;   // c1
    // the bus
    if (open && mayRead(t)) read(t);
    const comes = go && LONG[x.k]; const h = Q[0];
    if (!(comes && h && !Q.some((q) => first(q, i)) && !(miss && miss.end === undefined) && (P[h.i].k === 'sio' || (running(t) && t >= B.e - 3) || t === when.sio + 2))) store(t);
    if (go && (x.k === 'st' || x.k === 'sio' || x.sps) && places(t) >= 4) go = false;              // w8
    if (go) {
      if (x.k === 'st' || x.k === 'sio') Q.push({ i, at: t });
      if (LONG[x.k]) { L = { i }; open = { i, ask: t, beside: B && t < B.e, mark: B ? Math.max(B.last, B.s) : -99, chip: t < (when.sio ?? -99) + 2 }; if (mayRead(t)) read(t); }
      if (x.k === 'spad' && !x.sps && L) L.over = true;                                        // w5
      if (x.gte) { if (i + 1 < P.length && got[i + 1] < 0) { wantNext = i + 1; gN = x.gte; end = 1e9; } else end = t + x.gte + 1; }   // g1, m1
      if (x.k === 'mul') { multi = i; ready = t + (x.lat || 7); pend = i + 1 < P.length && got[i + 1] < 0 ? x.lat || 7 : 0; }   // w7, c6
    }
    store(t);
    if (miss && miss.asked >= 0 && miss.s < 0 && t >= miss.asked + 2 && t >= regWait + 2 && gapOk('fill', t) && !(B && t < B.e + 2) && !(open && goesFirst())) { miss.s = t; when.fill = t - (miss.a & 3); for (let w = miss.a & 3, n = 0; w < 4; w++, n++) inC.set((miss.a & ~3) + w, t + 2 + n); }   // c2, c3
    if (miss && miss.asked < 0 && t > miss.at && (go || i < 0 || (open && open.ask < miss.at && !goesFirst()))) { miss.asked = t; }   // c1, c8
    // up the stages
    if (go) S.M = -1;
    if (S.M < 0 && S.A >= 0) { const y = P[S.A]; let up = true;
      if (y.k === 'mf') { const need = pend ? 1e9 : ready; if (t + 1 < need && !(t + 1 === need - 1 && away !== S.A)) { up = false; away = S.A; } }   // w7
      if (y !== undefined && S.A > 0 && P[S.A - 1].jmp && S.A + 1 < P.length && !(got[S.A + 1] >= 0 && t + 1 >= got[S.A + 1] + 2)) up = false;   // c5
      if (up) { S.M = S.A; S.A = -1; } }
    if (S.A < 0) { S.A = S.R; S.R = -1; }
    if (miss && miss.end !== undefined && miss.end < t) miss = null;
    // the fetch
    if (S.R < 0 && S.F < P.length) { const f = S.F, a = adr[f], j = f > 1 && P[f - 2].jmp; let ok = true;
      if (j && target !== f) { if (miss) late = true; if (miss || (late && t < lineEnd + 2)) ok = false; else { target = f; late = false; } }   // c5
      if (ok) { if (has(a, t)) { got[f] = t; S.R = f; S.F++; if (wantNext === f) { end = t + 2 + gN + 1; wantNext = -1; } if (pend && multi === f - 1) { ready = t + 2 + pend; pend = 0; } }
        else if (!miss) miss = { at: t, a, asked: -1, s: -1, now: -1 }; } }
    if (S.F >= P.length && S.R < 0 && S.A < 0 && S.M < 0 && !open) break;
  }
  return out;
}
module.exports = { run };
if (require.main === module) {
  const E = require('./engine.js'), C = require('./gtetime.js'), K = require('./calc.js');
  for (const t of process.argv.length > 2 ? process.argv.slice(2) : ['pair-dep', 'pair-ext', 'pair-cdep', 'pair-cext', 'warm-blocks', 'cold-fresh', 'cold-behind', 'cold-ties', 'j9lad', 'gtwait', 'irgb', 'gtecold', 'gteabl1', 'lc2', 'gtebr', 'waits', 'random', 'gtw'])
    for (const col of /^pair|blocks|cold-|j9/.test(t) ? ['-'] : /gtwait|irgb/.test(t) ? ['warm'] : ['warm', 'cold']) { let n = 0, a = 0, b = 0, same = 0; const bad = [];
      const seen = new Set(); for (const u of require('./groups.js')[t] || [t]) { const p = E.logs(u).find((x) => /SCPH-7001/.test(x)); if (!p || seen.has(p)) continue; seen.add(p);
        const text = [...K.cellsOf(u, E.text(p), '', col)], q = C.run; C.run = run; const mine = [...K.cellsOf(u, E.text(p), 'T', col)]; C.run = q;
        text.forEach((c, i) => { n++; a += c.v === c.p; b += c.v === mine[i].p; same += c.p === mine[i].p; if (c.p !== mine[i].p) bad.push(c.key + ' console ' + c.v + ' page ' + c.p + ' text ' + mine[i].p); }); }
      console.log(t, col, 'numbers', n, 'gtetime', a, 'text', b, 'alike', same); if (process.env.SHOW) console.log(bad.slice(0, +process.env.SHOW).map((x) => '   ' + x).join('\n')); }
}
