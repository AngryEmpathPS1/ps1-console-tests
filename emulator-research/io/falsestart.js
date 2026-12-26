'use strict';
// Finding 30's second rule: what the receiver does after a stop bit. For WAIT ticks behind the sample of a stop bit, good or bad, it doesn't look (a tick is BAUD cycles). A line that is low then is a start edge:
// the first sample follows 7 ticks later at factor 16, 31 at factor 64. If the line is high at that sample there was no start, and it waits for the next falling edge. WAIT = 2; null = the older idea: a line low behind a bad stop is a start at once.
// Followed byte for byte through a stream: every place the first sample after a falling edge may have (a tick early to the middle) is kept as long as the log agrees. A row counts up to its first byte that no place explains.
const S = require('./sampler.js'), E = require('./engine.js'), fs = require('fs'), path = require('path');
const SENT = [0x00, 0xff, 0x55, 0xaa, 0x0f, 0xf0, 0x01, 0x80, 0x7f, 0xfe, 0x33, 0xcc, 0x81, 0x7e, 0x3c, 0xc3];   // sio1-rates' sixteen bytes
// the line as a list of [level, until], in cycles: bytes with a mode's format, a pause of gap cycles behind each
function wire(bytes, mode, L, gap) { const w = []; let t = 0; const put = (v, n) => { t += n; w.push([v, t]); }; for (const b of bytes) { const n = 5 + ((mode >> 2) & 3); let ones = 0; put(0, L); for (let k = 0; k < n; k++) { const v = (b >> k) & 1; ones += v; put(v, L); } if (mode & 0x10) put((ones & 1) ^ (mode & 0x20 ? 0 : 1), L); put(1, L * ((mode >> 6) === 3 ? 2 : (mode >> 6) === 2 ? 1.5 : 1) + gap); } return w; }
const at = (w, t) => { for (const [v, end] of w) if (t < end) return v; return 1; };
const fall = (w, t) => { let was = 1, from = 0; for (const [v, end] of w) { if (!v && was && from >= t) return from; was = v; from = end; } return null; };
// how many of the logged bytes the rule follows; B = the receiver's bit, tick = its BAUD
// same(byte, flags, i): is that what the log has at place i? more (an object) learns whether the rule wants another byte behind the last one
function follow(w, B, tick, mode, log, WAIT, same = (v, f, i) => v.toString(16).toUpperCase().padStart(2, '0') + (f || '.') === log[i], more = {}) {
  const n = 5 + ((mode >> 2) & 3), first = []; for (let s = B / 2 - tick; s <= B / 2; s += tick / 18) first.push(s);
  let wait = new Set([0]), low = new Set(), i = 0;   // wait: moments from which a falling edge is waited for; low: moments of a first sample that a line already low has set
  for (; i < log.length; i++) {
    const start = new Set(), w2 = new Set(), l2 = new Set(); let ok = false;
    for (const c of low) if (at(w, c)) wait.add(c); else start.add(c);
    for (const t of wait) { const e = fall(w, t); if (e !== null) for (const s of first) start.add(e + s); }
    for (const c of start) { let v = 0, ones = 0, k = 1, flags = ''; for (; k <= n; k++) { const x = at(w, c + k * B); v |= x << (k - 1); ones += x; } if (mode & 0x10) { const x = at(w, c + k++ * B); if (x !== ((ones & 1) ^ (mode & 0x20 ? 0 : 1))) flags += 'P'; }
      const stop = c + k * B, good = at(w, stop); if (!good) flags += 'F'; if (!same(v, flags, i)) continue; ok = true;
      const look = WAIT === null ? stop : stop + WAIT * tick; if (at(w, look) || (WAIT === null && good)) w2.add(look); else l2.add(look + B / 2 - tick); }
    if (!ok) break; wait = w2; low = l2;
  } more.wanted = i === log.length && [...low].every((c) => !at(w, c) || fall(w, c) !== null) && [...wait].every((t) => fall(w, t) !== null) && low.size + wait.size > 0; return i;
}
// the slowest rows of a sampling test, 8 data bits, from m0 on (the pause between two bytes isn't logged: the best of the ones tried)
function slow(test, m0, WAIT) { const B = test.endsWith('64') ? 320 : 288, tick = B === 320 ? 5 : 18; let best = 0, n = 0, gaps = []; const R = E.logs(test).flatMap((p) => S.rows(E.text(p))).filter((r) => r.n === 8 && r.m >= m0); for (let g = 1200; g <= 1500; g += 3) { let ok = 0; n = 0; for (const r of R) { const log = r.src.replace(/^.*?: +\d+: /, '').trim().split(/\s+/); n += log.length; ok += follow(wire(Array(8).fill(0x55), 0x4e, r.L, g), B, tick, 0x4e, log, WAIT); } if (ok > best) { best = ok; gaps = []; } if (ok === best) gaps.push(g); } return { ok: best, n, gaps: [gaps[0], gaps[gaps.length - 1]] }; }
// sio1-rates, one console's log: the rows at BAUD 18 whose bytes follow each other without a pause; ppm = how much longer the sender's bit is on the receiver's clock
const PPM = { 7501: -36, '5501 #2': 36 };   // two-consoles/2026-11-07-clocks/clocks.txt: the second SCPH-5501's clock is 35.94 ppm faster than the first SCPH-7501's
function rates(t, WAIT, ppm) { let ok = 0, n = 0, rows = 0; const short = []; for (const l of t.split('\n')) { const m = /^row +(\d+) +(\w\w)\/(\d+) -> (\w\w)\/18: +\d+: (.*)$/.exec(l); if (!m) continue; const log = m[5].trim().split(/\s+/), k = follow(wire(SENT, parseInt(m[2], 16), 16 * m[3] * (1 + ppm / 1e6), 0), 288, 18, parseInt(m[4], 16), log, WAIT); rows++; n += log.length; ok += k; if (k < log.length) short.push(m[1] + ':' + k + '/' + log.length); } return { ok, n, rows, short }; }
// sio1-stim: a Pico as the sender; the stim.json beside the log has the edges it put on the line. null: the bytes weren't read as they came
function stim(p, t, WAIT) {
  const set = /BAUD (\d+) MODE (\w+) CTRL \w+ flags (\d)/.exec(t); if (!set || set[3] !== '0' || !/ r \w\w/.test(t)) return null;
  const dir = path.join(E.ROOT, 'consoles', path.dirname(p)), own = path.basename(p).replace(/-runner\.txt$/, '-stim.json'), j = JSON.parse(fs.readFileSync(path.join(dir, fs.existsSync(path.join(dir, own)) ? own : 'stim.json'), 'utf8'));
  const w = []; j.edges.forEach((e, i) => { const next = j.edges[i + 1]; w.push([e.levels & 1, next ? next.t_us * 33.8688 : Infinity]); });
  const log = [...t.matchAll(/^E \d+ (\w+) r (\w\w)/gm)].map((m) => { const s = parseInt(m[1], 16); return [m[2].toUpperCase(), !!(s & 0x20), !!(s & 8)]; });
  // the test never clears the framing flag: once set it stays, so only the first bad stop shows in it
  const same = (v, f, i) => v.toString(16).toUpperCase().padStart(2, '0') === log[i][0] && (i && log[i - 1][1] ? true : log[i][1] === f.includes('F')), more = {};
  const ok = follow(w, 16 * set[1], +set[1], parseInt(set[2], 16), log, WAIT, same, more); return { ok, n: log.length, more: more.wanted };
}
// bad stops with no false byte behind them: the bytes of the rows with this bit length L, if every one of the eight came with a bad stop and none more did
function quiet(t, L) { let n = 0; for (const r of S.rows(t)) if (r.n === 8 && r.L === L && r.bytes.length === 8 && r.bytes.every((b) => b.f)) n += 8; return n; }
module.exports = { quiet, follow, wire, slow, rates, stim, PPM };
if (require.main === module) {
  for (const W of [2, 1, 3, 0, null]) {
    let ok = 0, n = 0; const short = []; for (const p of E.logs('sio1-rates')) { const u = E.unitOf(p), x = rates(E.text(p), W, PPM[u]); ok += x.ok; n += x.n; short.push(...x.short.map((s) => u + ' row ' + s)); }
    console.log('wait', W === null ? 'none, only behind a bad stop' : W, '| sio1-rates', ok + '/' + n, W === 2 ? short.join(' ') : '', '| slow rows, factor 16', JSON.stringify(slow('sio1-sample', 16, W)), 'factor 64', JSON.stringify(slow('sio1-sample64', 16, W)));
  }
  for (const W of [2, 1, 3, 0, null]) { let ok = 0, n = 0, logs = 0, more = 0, sh = []; for (const p of E.logs('sio1-stim')) { const x = stim(p, E.text(p), W); if (!x) { if (W === 2) console.log('  not read as they came:', p); continue; } logs++; ok += x.ok; n += x.n; more += x.more ? 1 : 0; if (x.ok < x.n) sh.push(path.basename(p).replace('-runner.txt', '') + ':' + x.ok + '/' + x.n); } console.log('sio1-stim, wait', W, ok + '/' + n, logs, 'logs; another byte wanted in', more, sh.join(' ')); }
  let a = 0; for (const p of E.logs('sio1-rates')) a += rates(E.text(p), 2, 0).ok; console.log('wait 2, both clocks alike: sio1-rates', a);
}
