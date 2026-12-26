// hwtests/spu-envring's 464 rows (every attack, decay, sustain and release setting, a 4000h constant in voice 1's ring) through voice.js. node envring.js
const V = require('./voice.js'); const ram = new Uint8Array(0x1010); ram[0x1001] = 7; for (let i = 2; i < 16; i++) ram[0x1000 + i] = 0x44;
function setting(tag, s) { return tag === 'A' ? [(s << 8) | 0xF, 0x1FC0] : tag === 'D' ? [s << 4, 0x1FC0] : tag === 'S' ? [0xF, (s << 9) | 0x1F] : [0xF, 0x1FC0 | s]; }
function row(tag, s, on, c, off) { const [adsr1, adsr2] = setting(tag, s); const q = V.run({ ram, start: 0x1000, pitch: 0x1000, adsr1, adsr2, onset: on, c, len: 512, off: tag === 'R' ? off : -1 }); const o = []; let last = 0; for (let i = on; i < 512 && o.length < 8; i++) if (q.ring[i] !== last) { o.push(i + ':' + (q.ring[i] & 0xFFFF).toString(16)); last = q.ring[i]; } return [o.join(' '), q.maxP]; }
function rows(text) { return [...text.matchAll(/^([ADSR]) (\w+)((?: \d+:\w+)*)\r?$/gm)].map((m) => { const ch = m[3].trim().split(' ').filter(Boolean); const mine = ch.filter((x) => +x.split(':')[0] >= 8); return { tag: m[1], s: parseInt(m[2], 16), want: mine.join(' '), head: ch.length - mine.length, tail: ch.length === 8 }; }); }
const same = (a, b, n) => { const x = a.split(' ').slice(0, n), y = b.split(' ').slice(0, n); return x.join(' ') === y.join(' '); };
function score(text) {
  const W = rows(text); let best = null; const cut = (w) => 8 - w.head; const ok = (w, on, c, off) => { const [o, P] = row(w.tag, w.s, on, c, off); return [same(o, w.want, cut(w)), P, o]; };
  for (const on of [8, 9]) { let c = 0, n = 0; for (let P = 2; P <= 512; P *= 2) { const s = [c, c | (P >> 1)].map((x) => W.filter((w) => w.tag === 'A').filter((w) => { const r = ok(w, on, x); return r[1] === P && r[0]; }).length); if (s[1] > s[0]) c |= P >> 1; n += Math.max(...s); } if (!best || n > best.n) best = { n, on, c }; }
  let off = 0, on2 = -1; for (let o = 98; o < 112; o++) { const n = W.filter((w) => w.tag === 'R' && w.s < 40).filter((w) => ok(w, best.on, best.c, o)[0]).length; if (n > on2) { on2 = n; off = o; } }
  const r = { onset: best.on, c: best.c, off, rows: W.length, ok: 0, long: 0, longOk: 0, bad: [] };
  for (const w of W) { const [k, P, o] = ok(w, r.onset, r.c, off); if (P <= 512) { r.short = (r.short || 0) + 1; if (k) r.ok++; else r.bad.push([w.tag + w.s.toString(16), w.want, o]); } else { r.long++; let hit = 0; for (let t = 0; t < 64 && !hit; t++) hit = ok(w, r.onset, r.c + 512 * t, off)[0]; if (hit) r.longOk++; else r.bad.push([w.tag + w.s.toString(16), w.want, o]); } }
  return r;
}
module.exports = { score, row, rows };
if (require.main === module) { const E = require('../engine.js').as('spu'); for (const p of E.logs('spu-envring')) { const r = score(E.text(p)); console.log(E.unitOf(p), 'onset', r.onset, 'c', r.c, 'key off at', r.off, 'rows', r.rows, 'short', r.ok + '/' + r.short, 'long', r.longOk + '/' + r.long, p); if (process.argv[2]) r.bad.slice(0, +process.argv[2]).forEach((b) => console.log('   ', b.join(' | '))); } }
