// The engine behind check.js: opens the public logs and computes one number from its recipe in a chapter's json.
// A recipe is data, not code: { test, units, disc, notdisc, hdr, sec, re, g, all, keep, per, agg, over, div, dig } - see the top of check.js.
const fs = require('fs'), path = require('path');
const ROOT = process.env.PS1_CONSOLE_TESTS || path.join(__dirname, '..');   // the checkout this file lies in
const LEAD = { '57:59': 'xfiles', '27:30': 'doom', '70:39': 'ff7u1', '65:09': 'ff7jp3', '45:48': 'gameday', '62:56': 'motoracer', '76:07': 'metallica', '69:06': 'motocross', '70:25': 'ff7eu?', '44:10': 'ridgeracer?', '66:51': 'duke', '60:28': 'testdrive', '68:58': 'xfiles4' };
// The sound chapter counts a third SCPH-5501, repeated runs in one session ('-again', '-2') and the runner's own records (lock.json) as logs of their tests; the CD chapter does not.
let CHAPTER = 'cd'; const as = (c) => { if (c !== CHAPTER) { CHAPTER = c; IDX = null; CACHE.clear(); } return module.exports; };
let IDX = null, DISC = null; const TXT = {};
// some logs are UTF-16 (a console window's own file)
const raw = (p) => { const b = fs.readFileSync(path.join(ROOT, 'consoles', p)); return b[0] === 0xff && b[1] === 0xfe ? b.toString('utf16le').slice(1) : b.toString('latin1'); };
const text = (p) => (TXT[p] ??= raw(p).replace(/\r/g, ''));
// a third SCPH-5501 sits in unit-3, or in older checkouts in the first one's folder (sessions named u3); its drive finds no disc (its cd-scex log never leaves the lead-in), so its logs count only when asked for by name ('5501 #3')
// two-consoles/ (the ports chapter; '../two-consoles/<session>/...', seen from consoles/): the second SCPH-5501 and the first SCPH-7501, as that folder's README says
const unitOf = (p) => { const a = p.split('/'); if (p.endsWith('/relay.bin')) return 'pairs'; if (a[0] === '..') { const m = /-SCPH-(\d+)\.txt$/.exec(p); return m ? (m[1] === '5501' ? '5501 #2' : m[1]) : '?'; } if (a[0] === 'SCPH-5501' && (a[1] === 'unit-3' || /-u3-/.test(a[1]))) return '5501 #3'; return a[0].slice(5) + (a[1] === 'unit-2' ? ' #2' : a[1] === 'borrowed-1' ? ' #2' : ''); };
function index() {
  if (IDX) return IDX; IDX = {}; DISC = {};
  (function w(d, rel) {
    for (const f of fs.readdirSync(d, { withFileTypes: true })) {
      const r = rel ? rel + '/' + f.name : f.name;
      if (f.isDirectory()) { w(path.join(d, f.name), r); continue; }
      if (f.name === 'disc.json') { const j = JSON.parse(fs.readFileSync(path.join(d, f.name), 'utf8')); (DISC[rel] ??= new Set()).add(j.disc); continue; }
      if (f.name === 'lock.json' && CHAPTER === 'spu') { (IDX['runner-lock'] ??= []).push(r); continue; }
      { const m = CHAPTER === 'time' && /^SCPH-\d+\/2026-10-08-(toggle|x2sweep)\/.*\.json$/.exec(r); if (m) { (IDX['runner-' + m[1]] ??= []).push(r); continue; } }   // the starting program's own record of those sessions
      if (!f.name.endsWith('.txt')) continue;
      let b = f.name.replace(/\.txt$/, '').replace(/-(SCPH-\d+|runner|unirom).*$/, '');
      if (CHAPTER === 'gpu' || CHAPTER === 'cpu' || CHAPTER === 'gte') b = b.replace(/-again$/, '');
      if (CHAPTER === 'spu') b = b.replace(/-again$/, '').replace(/^(spu-(?:path|curvol|unk-1dbc|unk-kill))-\d$/, '$1').replace(/^dma-rates-1-1$/, 'dma-rates').replace(/^spu-bootprobe-log.*$/, 'spu-bootprobe');
      if (CHAPTER === 'dma') b = b.replace(/-again$/, '').replace(/^(dma-rates|mdec-time|mdec-qbias|mdec-round)-1-1$/, '$1').replace(/^(dma-otc-ioread2)-[0-9a-f]{8}$/, '$1');
      if (CHAPTER === 'time' || CHAPTER === 'system') b = b.replace(/-again$/, '');
      if (CHAPTER === 'io') b = b.replace(/^first-try-asleep$/, 'pocket-protect').replace(/^sw-?\d+$/, 'sio1-stim');   // runs of those tests, named by hand
      (IDX[b] ??= []).push(r);
      if (/^cd/.test(b)) { const m = leadOf(text(r)); if (m) (DISC[rel] ??= new Set()).add(m); }
    }
  })(path.join(ROOT, 'consoles'), '');
  // tests between two consoles: one log a console
  const pairs = path.join(ROOT, 'two-consoles');
  if (CHAPTER === 'io' && fs.existsSync(pairs)) for (const d of fs.readdirSync(pairs, { withFileTypes: true })) if (d.isDirectory()) for (const f of fs.readdirSync(path.join(pairs, d.name))) { const m = /^(sio1-[\w-]+?)-SCPH-\d+\.txt$/.exec(f); if (m) (IDX[m[1]] ??= []).push('../two-consoles/' + d.name + '/' + f); }
  // sio1-clocks: the relay's record of a session holds both consoles; the reader names the console of each number
  if (CHAPTER === 'time' && fs.existsSync(pairs)) for (const d of fs.readdirSync(pairs)) if (/clocks/.test(d) && fs.existsSync(path.join(pairs, d, 'relay.bin'))) (IDX['sio1-clocks'] ??= []).push('../two-consoles/' + d + '/relay.bin');
  return IDX;
}
function leadOf(t) { const m = /(?:lead-out(?: at)?|sectors \(|lead-out\)\s+INT3 02) ?\(?(\d\d)[: ](\d\d)/.exec(t); return m ? LEAD[m[1] + ':' + m[2]] || 'lead-out ' + m[1] + ':' + m[2] : null; }
// the disc a log ran on: its own printed lead-out, its session's, else 'unrecorded' (October's sessions: The X-Files by the README)
function discOf(p) {
  // the PSone run of 2026-11-10 printed a stale table of contents; its NOTE.txt says The X-Files. The second 5501's folder of that day without a disc name is its X-Files half (the other half is '-doom').
  if (/SCPH-101\/2026-11-10-qlag-xfiles|unit-2\/2026-11-10-qlag\//.test(p)) return 'xfiles';
  index(); const own = leadOf(text(p)); if (own) return own;
  if (/-year-duke-/.test(p)) return 'duke';   // sessions named after their disc; the runs beside it print Duke Nukem: Total Meltdown's lead-out
  const s = DISC[p.slice(0, p.lastIndexOf('/'))]; if (s && s.size === 1) return [...s][0];
  if (s) return 'one of ' + [...s].join('/');
  const day = /(\d{4}-\d\d-\d\d)/.exec(p)[1];
  if (/^SCPH-5000/.test(p)) return 'ff7jp3';
  return day < '2026-11-01' ? 'xfiles' : 'unrecorded';
}
let ONLY = null; const only = (set) => { ONLY = set; };   // check.js: the logs the page knows; runs added to the checkout later are counted as NEW, not used
// graphics chapter: a log made with GP0(03h) left set (finding 73) counts only when a selector asks for it by its path
const SLOW = /slowvram|2026-11-01-wh|l00-slow-wh/;
function logs(test, o = {}) {
  if (CHAPTER === 'gpu') { const G = require('./gpu/groups.js')[test]; if (G) return G.flatMap((t) => logs(t, o)); }   // G:name, several tests read as one
  if (CHAPTER === 'gte') { const G = require('./gte/groups.js')[test]; if (G) return G.flatMap((t) => logs(t, o)); }
  const L = (index()[test] || []).filter((p) => {
    if (ONLY && !ONLY.has(p)) return false; if (CHAPTER === 'gpu' && !o.path && SLOW.test(p)) return false;
    const u = unitOf(p); if (u === '5501 #3' && CHAPTER === 'cd' && !(o.units && o.units.includes(u))) return false;
    if (o.units && !o.units.includes(u)) return false; if (o.not && o.not.includes(u)) return false;
    if (o.path && !new RegExp(o.path).test(p)) return false; if (o.notpath && new RegExp(o.notpath).test(p)) return false;
    if (o.disc && ![].concat(o.disc).includes(discOf(p))) return false; return true;
  });
  return L.sort();
}
const num = (s) => { s = String(s).trim(); if (/^\d+:\d\d:\d\d$/.test(s)) { const a = s.split(':'); return (+a[0] * 60 + +a[1]) * 75 + +a[2]; } return Number(s); };
const S = {
  min: (a) => Math.min(...a), max: (a) => Math.max(...a), mean: (a) => a.reduce((x, y) => x + y, 0) / a.length, sum: (a) => a.reduce((x, y) => x + y, 0),
  median: (a) => { const b = [...a].sort((x, y) => x - y), n = b.length; return n % 2 ? b[(n - 1) / 2] : (b[n / 2 - 1] + b[n / 2]) / 2; },
  sd: (a) => { const m = S.mean(a); return Math.sqrt(S.mean(a.map((x) => (x - m) ** 2)) * a.length / (a.length - 1)); }, count: (a) => a.length,
};
// the samples of a recipe: [{ v, unit, p, line, src }]
const reader = (n) => (CHAPTER === 'spu' ? require('./spu/calc.js') : CHAPTER === 'gpu' ? require('./gpu/calc.js') : CHAPTER === 'cpu' ? require('./cpu/calc.js') : CHAPTER === 'io' ? require('./io/calc.js') : CHAPTER === 'dma' ? require('./dma/calc.js') : CHAPTER === 'time' ? require('./time/calc.js') : CHAPTER === 'gte' ? require('./gte/calc.js') : CHAPTER === 'system' ? require('./system/calc.js') : require('./calc.js'))[n];
function samples(r) {
  const out = [];
  for (const p of logs(r.test, r)) {
    const unit = unitOf(p);
    if (r.calc) { for (const s of reader(r.calc)(text(p), r, { p, unit, disc: discOf(p), root: ROOT })) out.push({ unit, p, ...s }); continue; }
    const re = new RegExp(r.re, r.all ? 'g' : ''), hdr = r.hdr && new RegExp(r.hdr), sec = r.sec && new RegExp(r.sec);
    let inside = !sec, lines = text(p).split('\n');
    for (let i = 0; i < lines.length; i++) {
      const L = lines[i];
      if (sec && (hdr ? hdr.test(L) : /^\S/.test(L))) { inside = sec.test(L); if (!r.same) continue; }
      if (!inside) continue;
      const ms = r.all ? [...L.matchAll(re)] : [re.exec(L)].filter(Boolean);
      for (const m of ms) for (const g of [].concat(r.g ?? 1)) if (m[g] !== undefined) out.push({ v: num(m[g]), unit, p, line: i + 1, src: L.trim().slice(0, 160) });
    }
  }
  return r.keep ? out.filter((s) => (r.keep[0] === undefined || r.keep[0] === null || s.v >= r.keep[0]) && (r.keep[1] === undefined || r.keep[1] === null || s.v <= r.keep[1])) : out;
}
const CACHE = new Map();
function get(r) { const k = JSON.stringify([r.test, r.units, r.not, r.path, r.notpath, r.disc, r.calc, r.a, r.re, r.g, r.all, r.hdr, r.sec, r.same, r.keep, r.first]); if (!CACHE.has(k)) CACHE.set(k, samples(r)); return CACHE.get(k); }
function agg(s, a) {
  const v = s.map((x) => x.v);
  if (a === 'runs') return new Set(s.map((x) => x.p)).size; if (a === 'units') return new Set(s.map((x) => x.unit)).size;
  let m; if ((m = /^count([<>=]=?)(-?[\d.]+)$/.exec(a))) { const t = +m[2], f = { '<': (x) => x < t, '>': (x) => x > t, '=': (x) => x === t, '<=': (x) => x <= t, '>=': (x) => x >= t }[m[1]]; return v.filter(f).length; }
  if ((m = /^pct([<>=]=?)(-?[\d.]+)$/.exec(a))) return 100 * agg(s, 'count' + m[1] + m[2]) / v.length;
  if ((m = /^q(\d+)$/.exec(a))) { const b = [...v].sort((x, y) => x - y); return b[Math.min(b.length - 1, Math.floor(b.length * m[1] / 100))]; }
  // 'gridpct': the share (%) of the values within a quarter of a period of their common grid, 'gridr': how strongly they share one (0 to 1); the period is one turn of the disc at LBA 0 at 1x
  if (a === 'gridpct' || a === 'gridr') { const T = Math.sqrt(89.73) * 451584; let c = 0, d = 0; for (const x of v) { c += Math.cos(2 * Math.PI * x / T); d += Math.sin(2 * Math.PI * x / T); } if (a === 'gridr') return Math.hypot(c, d) / v.length; const ph = Math.atan2(d, c); return 100 * v.filter((x) => Math.cos(2 * Math.PI * x / T - ph) > 0).length / v.length; }
  // step: the runs' lists side by side, max - min over the runs at each place of the list, then the mean over the places
  if (a === 'step') { const G = {}; for (const x of s) (G[x.p] ??= []).push(x.v); const L = Object.values(G), n = Math.min(...L.map((l) => l.length)); let t = 0; for (let i = 0; i < n; i++) { const c = L.map((l) => l[i]); t += Math.max(...c) - Math.min(...c); } return t / n; }
  // turn^2 = A + B x LBA (a spiral at constant linear speed): least squares over the samples' (x, v)
  // (fitn: how many samples; a window more than 0.5 sector off the median-based first line is a head that turned back twice or was moved - left out, and counted by fitout)
  if (/^fit/.test(a)) { const all = s.length; { const T0 = s.map((q) => q.v * q.v - 0.0012 * q.x), m0 = S.median(T0); s = s.filter((q) => Math.abs(q.v - Math.sqrt(Math.max(0, m0 + 0.0012 * q.x))) < 0.5); v.length = 0; for (const q of s) v.push(q.v); } if (a === 'fitn') return s.length; if (a === 'fitout') return all - s.length; const n = s.length, X = s.map((q) => q.x), Y = v.map((q) => q * q), mx = S.mean(X), my = S.mean(Y); let b = 0, d = 0; for (let i = 0; i < n; i++) { b += (X[i] - mx) * (Y[i] - my); d += (X[i] - mx) ** 2; } b /= d; const A = my - b * mx; if (a === 'fitA') return A; if (a === 'fitB') return b; if (a === 'fit0') return Math.sqrt(A); const res = s.map((q) => q.v - Math.sqrt(A + b * q.x)); return a === 'fitrms' ? Math.sqrt(S.mean(res.map((q) => q * q))) : S.max(res.map(Math.abs)); }
  return S[a](v);
}
function compute(r) {
  const s = get(r); if (!s.length && r.zero) return { v: 0, n: 0, logs: logs(r.test, r) }; if (!s.length) return { v: NaN, n: 0, logs: [] };
  let v, at = null;
  if (r.per) { const G = {}; for (const x of s) (G[r.per === 'unit' ? x.unit : x.p] ??= []).push(x); v = S[r.over](Object.values(G).map((a) => agg(a, r.agg))); }
  else v = agg(s, r.agg);
  at = s.find((x) => x.v === v) || null;
  return { v: v / (r.div || 1) + (r.add || 0), n: s.length, logs: [...new Set(s.map((x) => x.p))], at };
}
function show(v, r) { if (Number.isNaN(v)) return 'NaN'; let t = Number(v).toFixed(r.dig ?? 0); if (CHAPTER === 'gpu' || CHAPTER === 'cpu' || CHAPTER === 'dma' || CHAPTER === 'time' || CHAPTER === 'gte' || CHAPTER === 'system') t = t.replace(/^-(?=[0.]+$)/, ''); if (r.plain) return t; const [i, f] = t.split('.'); return i.replace(/\B(?=(\d{3})+(?!\d))/g, ',') + (f ? '.' + f : ''); }
module.exports = { as, only, ROOT, index, logs, discOf, unitOf, text, samples: get, compute, show, agg, S };
