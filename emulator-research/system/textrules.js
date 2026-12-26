'use strict';
// The rules of findings Y5 and Y6, programmed from the sentences of ../system.md alone, and scored on every public log of their tests. node textrules.js
const E = require('./engine.js'); let bad = 0;
const say = (n, ok, all) => { console.log(n + ': ' + ok + ' of ' + all); if (ok !== all) bad++; };
// Y5, first sentence: behind a slow read whose register has bit 10 set, a store to a delay register or a load of CD_DELAY waits until COM2 - 2 cycles behind the read's end.
// The BIOS ROM byte read ends 8 cycles after it starts (CPU finding 59). In the row 'none' at G = 0 the closing Timer 2 read waits for the read: 17 cycles; so the read's end is at 17 less the cost
// of that timer read, and an access that starts there takes the row's own time at COM2 = 1 with G no-ops gone by: the later of the two moments wins.
{ let ok = 0, n = 0; for (const p of E.logs('bus-float2')) { const T = E.text(p).split('\n').map((l) => /^ +S F(\d+) X (\w+) +(.*)$/.exec(l)).filter(Boolean).map((m) => ({ F: +m[1], X: m[2], v: m[3].trim().split(/\s+/).map(Number) }));
  const one = (X) => T.find((r) => r.F === 1 && r.X === X).v;
  for (const r of T) r.v.forEach((v, k) => { const free = one(r.X)[k]; let want = free; if (r.X !== 'none') { const atEnd = one(r.X)[0]; want = Math.max(free, atEnd + Math.max(0, r.F - 2)); } n++; if (want === v) ok++; }); }
  say('Y5 bus-float2, all cells', ok, n); }
// Y5: only bit 10 with COM2 matters behind an SPU read (bus-float5): B the bits 8-10, C the three fields (floating, hold, recovery)
{ let ok = 0, n = 0; for (const p of E.logs('bus-float5')) { const T = E.text(p).split('\n').map((l) => /^ +S C (\w)(\w)(\w) B (\d) X (\w+) +(\d+) (\d+) (\d+)$/.exec(l)).filter(Boolean).map((m) => ({ F: parseInt(m[1], 16), B: +m[4], X: m[5], v: m.slice(6, 9).map(Number) }));
  const free = (X) => T.find((r) => r.B === 0 && r.X === X).v;
  for (const r of T) { const wait = r.X !== 'non' && r.B & 4 ? Math.max(0, r.F - 2) : 0; const grows = r.v[0] > free(r.X)[0], should = wait > 5; n++; if (grows === should) ok++; } }
  say('Y5 bus-float5, which rows are longer', ok, n); }
// Y6: a turn takes the loop's own time (the shortest at any COM_DELAY), or 16 + COM0 for each SPU read in it if that is more; a loop without the SPU never changes
{ let ok = 0, n = 0; for (const t of ['at-com0b', 'at-com0']) for (const p of E.logs(t)) { const L = E.text(p).split('\n'), h = L.findIndex((x) => /^COM_DELAY /.test(x)), names = L[h].trim().split(/\s+/).slice(1); const R = {};
  for (const l of L.slice(h + 1)) { const m = /^([0-9A-F]{8}) +([\d ]+)$/.exec(l.trim()); if (m) R[m[1]] = m[2].trim().split(/\s+/).map((v) => v / 64); }
  for (const c in R) names.forEach((s, k) => { const com0 = parseInt(c, 16) & 15, spu = s === 'SP2' ? 2 : /^CD/.test(s) ? 0 : 1; const want = Math.max(Math.min(...Object.values(R).map((v) => v[k])), spu * (16 + com0)); n++; if (Math.abs(R[c][k] - want) <= 0.1) ok++; else if (process.argv[2]) console.log(t, c, s, R[c][k], want); }); }
  say('Y6 both tests, all cells to 0.1 cycle', ok, n); }
process.exit(bad ? 1 : 0);
