// node recheck.js [another checkout], in this folder: findings 1, 31, 38, 52, 55, 59, 60, 61, 63, 66 and 70, and parts of 5, 8, 13, 29, 35, 48, 50, 58, 64, 65 and 71, worked out a second time, by code that shares nothing with
// engine.js / calc.js (line by line, its own file list, its own median). Each value is looked up in the finding's text in cd.md.
'use strict';
const fs = require('fs'), path = require('path');
const ROOT = path.join(process.argv[2] || path.join(__dirname, '..'), 'consoles');
if (!fs.existsSync(ROOT)) { console.log('The logs are not here: this script needs the whole repository around it, or the path of a checkout as its argument.'); process.exit(1); }
const all = [];
(function walk(d) { for (const e of fs.readdirSync(d, { withFileTypes: true })) { const p = d + '/' + e.name; if (e.isDirectory()) walk(p); else if (e.name.endsWith('.txt')) all.push(p.replace(/\\/g, '/')); } })(ROOT);
const known = new Set(Object.values(JSON.parse(fs.readFileSync(path.join(__dirname, 'cd.json'), 'utf8')).logsets).flat());   // only which logs the page is about: runs added to the checkout later stay out
const model = (p) => p.split('/consoles/')[1].split('/')[0].replace('SCPH-', '') + (/\/(unit-2|borrowed-1)\//.test(p) ? ' #2' : p.includes('/unit-3/') || /SCPH-5501\/[^/]*-u3-/.test(p) ? ' #3' : '');
const logs = (t) => all.filter((p) => { const b = p.split('/').pop(); return known.has(p.split('/consoles/')[1]) && (b.startsWith(t + '-SCPH') || b === t + '-runner.txt' || new RegExp('^' + t + '-runner[-.\\d]*txt$').test(b)) && model(p) !== '5501 #3'; });
const lines = (p) => fs.readFileSync(p, 'latin1').split(/\r?\n/);
const med = (a) => { const s = [...a].sort((x, y) => x - y), h = s.length >> 1; return s.length % 2 ? s[h] : (s[h - 1] + s[h]) / 2; };
const mm = (a) => [Math.min(...a), Math.max(...a)];
const com = (v, d = 0) => { const [i, f] = v.toFixed(d).split('.'); return i.replace(/\B(?=(\d{3})+$)/g, ',') + (f ? '.' + f : ''); };
const page = fs.readFileSync(path.join(__dirname, 'cd.md'), 'utf8').replace(/\r/g, '');
const text = (n) => { const i = page.indexOf(`\n### ${n}. `); const j = page.slice(i + 5).search(/\n##/); return page.slice(i, i + 5 + j); };
let ok = 0, bad = 0;
const want = (n, what, s) => { const y = text(n).includes(s); y ? ok++ : bad++; console.log(`${y ? 'same ' : 'OTHER'} ${n} ${what}: ${s}`); };
const by = (list, f) => { const o = {}; for (const p of list) for (const v of f(p)) (o[model(p)] = o[model(p)] || []).push(v); return o; };

// 31: INT2 of the Init that ends each stopped block
const st = (mode) => (p) => { const L = lines(p), r = []; let on = 0; for (const l of L) { if (/^STOPPED AT DOUBLE/.test(l)) on = 2; else if (/^STOPPED/.test(l)) on = 1; else if (/^\S/.test(l)) on = 0; const m = on === mode && l.match(/^ +Init +INT3 +\d+ \(\w+\) +INT2 +(\d+)/); if (m) r.push(+m[1] / 33868800); } return r; };
const a1 = by(logs('cd-init'), st(1)), a2 = by(logs('cd-init'), st(2));
for (const u of ['1001', '5000']) { want(31, u + ' 2x', com(med(a2[u]), 2)); want(31, u + ' 1x', com(med(a1[u]), 2)); }
const gap = Object.keys(a1).filter((u) => !['1001', '5000'].includes(u)).map((u) => Math.abs(+med(a2[u]).toFixed(2) - +med(a1[u]).toFixed(2)));
want(31, 'largest difference on the others', com(Math.max(...gap), 2)); console.log('      others: ' + gap.length + ' units');

// 38: first position, and the bit's end, in cd-lid-sweep3
const pos = by(logs('cd-lid-sweep3'), (p) => lines(p).map((l) => l.match(/GetlocP answered a position at \+([\d.]+)/)).filter(Boolean).map((m) => +m[1]));
const eu = pos['7502'], us = Object.keys(pos).filter((u) => u !== '7502').flatMap((u) => pos[u]);
want(38, '7502', mm(eu).map((v) => com(v, 2)).join(' - ')); want(38, 'others', mm(us).map((v) => com(v, 2)).join(' - '));
// the bit straight from the list of changes: [49h] with bit 3 set, then the first value without it
const bit = by(logs('cd-lid-sweep3'), (p) => { const r = []; let up = 0, on = 0; for (const l of lines(p)) { if (/^after the shut/.test(l)) { on = 1; up = 0; } if (!on) continue; for (const m of l.matchAll(/\+([\d.]+) s \[49h\] (-?\d+)/g)) { if (!up && +m[2] >= 0 && (+m[2] & 8) && +m[1] > 1) up = +m[1]; else if (up && !(+m[2] & 8)) { r.push(+m[1]); on = 0; break; } } } return r; });
console.log('      bit 3 clear again, from the change lists: ' + Object.keys(bit).map((u) => u + ' ' + mm(bit[u]).join('-') + ' (' + bit[u].length + ')').join(', '));

// 52: landing = first sector shown more than 150 sectors from the origin's; tracks from the geometry of finding 43
const tr = (lba) => (Math.sqrt(89.73 + 0.0012058 * lba) - Math.sqrt(89.73)) * 2 / 0.0012058;
const msf = (s) => { const [m, c, f] = s.split(':').map(Number); return (m * 60 + c) * 75 + f - 150; };
const swing = (t) => { const o = {}; for (const p of logs(t)) for (const l of lines(p)) { const m = l.match(/^B (\S+) (out|in) +(\d+): from \d+\+\d+ INT1 [\d.]+=(\S+) : (.*)/); if (!m) continue; const T = msf(m[4]), S = m[5].trim().split(/ +/).map((x) => +x.split(':')[1]); const j = S.find((x) => Math.abs(x - S[0]) > 150); if (j === undefined) continue; const k = p + m[1] + m[2]; (o[k] = o[k] || []).push(tr(T + j) - tr(T)); } return Object.values(o).filter((v) => v.length > 5).map((v) => Math.max(...v) - Math.min(...v)); };
const s1 = swing('cd-jump-angle'), s2 = swing('cd-jump-angle2x');
want(52, 'median 1x', com(med(s1), 1) + ' tracks at 1x'); want(52, 'median 2x', com(med(s2), 1) + ' at 2x'); want(52, 'largest 1x', 'up to ' + com(Math.max(...s1)) + ' tracks');

// 55
const ls = logs('cd-lockstate').filter((p) => model(p) === '5501 #2'), T = [], F = []; let locked = 0;
for (const p of ls) for (const l of lines(p)) { let m; if ((m = l.match(/^ +ReadN, after the unlock +INT3 02 \| INT5 06 04 after (\d+)/))) T.push(+m[1] / 33868800); if (/^ +ReadN, after 56h +INT5 03 40/.test(l)) locked++; if (/^ +ReadN, as found +INT3 02 \| INT5 06 04/.test(l)) F.push(1); }
want(55, 'refused after 56h', `(${locked} of ${ls.length} runs)`); want(55, 'time to 06h 04h', mm(T).map((v) => com(v, 2)).join(' to ')); want(55, 'found unlocked', `all ${F.length} runs`);

// 59
let n16 = 0, n15 = 0; const pr = logs('cd-param1'); for (const p of pr) { const x = lines(p).join('\n'); if (/^PRM 15 .*bit4=1$/m.test(x)) n15++; if (/^PRM 16 .*bit4=0$/m.test(x)) n16++; }
want(59, '16 deep', `(${Math.min(n15, n16)} of ${pr.length} units)`);
const rg = logs('cd-regs1'); let good = 0; for (const p of rg) { let y = 1; for (const l of lines(p)) { let m = l.match(/^IRQEN w=(\w\w) r=(\w\w)/); if (m && parseInt(m[2], 16) !== (parseInt(m[1], 16) & 31 | 0xE0)) y = 0; m = l.match(/^INT5 m=(\w\w) i=(\d) s=(\d)/); if (m && (m[2] !== '5' || +m[3] !== +!!(parseInt(m[1], 16) & 5))) y = 0; } good += y; }
want(59, 'both register rules in every row', `(${good} of ${rg.length} units for 02h`);

// 60
const cs = logs('cd-store'), per = (what) => { const o = by(cs, (p) => lines(p).map((l) => l.match(new RegExp('^  ' + what + ' .*->\\s+([\\d.-]+) cycles'))).filter(Boolean).map((m) => +m[1])); return Object.values(o).map((v) => v.reduce((a, b) => a + b, 0) / v.length); };
want(60, 'one, two', com(Math.max(...per('sb alone'), ...per('sb x2')), 1) + ' cycles'); want(60, 'four', mm(per('sb x4')).map((v) => com(v, 1)).join(' - ')); want(60, 'eight', mm(per('sb x8')).map((v) => com(v, 1)).join(' - ')); want(60, 'units', per('sb x4').length + ' units, ' + cs.length + ' logs');

// 61
const ahead = [], pk = { 80: [], 40: [] }, from = [], seq = {};
for (const p of logs('cd-xa')) { let on = 0, vol = '', i1 = 0; for (const l of lines(p)) { let m; if ((m = l.match(/^ +Setmode (\w\w)h: +(\d+) INT1s from LBA (\d+): (\w+)/))) { if (m[1] !== '00') from.push(+m[3]); seq[m[1]] = (seq[m[1]] || '') + m[4]; } if (/^IMPULSE/.test(l)) { on = /37,800/.test(l); vol = (l.match(/drive volume (\w\w)h/) || [, '80'])[1]; vol = /CD input volume 4000h/.test(l) ? 'x' : vol; i1 = 0; } else if (/^[A-Z]/.test(l)) on = 0; if (!on) continue; if ((m = l.match(/first INT1 \(the data sector after it\) (\d+)/))) i1 = +m[1]; if ((m = l.match(/playback: first sample (\d+), last \d+ \(\d+ samples\); peak (-?\d+)/)) && +m[1] && +m[1] < 0x80000000 && i1) { ahead.push(i1 - +m[1]); if (pk[vol]) pk[vol].push(+m[2]); } } }
want(61, 'lead of the sound, median', com(med(ahead)) + ' cycles before'); want(61, 'count', 'median of ' + ahead.length); want(61, 'range', mm(ahead).map((v) => com(v)).join(' - '));
want(61, 'first INT1 with the filter', 'LBA ' + [...new Set(from)].map((v) => com(v)).join('/')); want(61, 'peak at 80h', com(Math.max(...pk[80]))); want(61, 'peak at 40h', com(Math.max(...pk[40])));
console.log('      audio sectors under 08h / 48h: ' + ['08', '48'].map((k) => (seq[k].match(/A/g) || []).length).join(' / ') + ', under 00h ' + (seq['00'].match(/A/g) || []).length);

// 66
const G = {}; const grids = all.filter((p) => /\/cd-dma3grid\d?-[0-9a-f]{8}-runner\.txt$/.test(p));
for (const p of grids) for (const l of lines(p)) { const m = l.match(/^(?:(11\w{6}) B\w+ |(cached|uncached) )?P([A-Z])(?: K\d)?: (.*)/); if (!m) continue; const kind = (m[1] === '11000100' ? 'chop' : m[1] === '11430100' ? 'chop8' : m[2] === 'uncached' ? 'unc' : !m[1] && !m[2] ? 'g1' : 'plain') + m[3]; for (const c of m[4].matchAll(/N(\d):(\d+)\//g)) ((G[kind] = G[kind] || {})[c[1]] = G[kind][c[1]] || []).push(+c[2]); }
const rg2 = (v) => { const [a, b] = mm(v); return a === b ? com(a) : com(a) + ' - ' + com(b); };
for (const n of [0, 1, 2, 3, 4, 8]) want(66, n + ' nops', `| ${n} | ${rg2(G.g1T[n])} | ${rg2(G.g1D[n])} | ${rg2(G.g1C[n])} | ${rg2(G.g1R[n])} | ${rg2(G.g1W[n])} | ${rg2(G.g1G[n])} |`);
want(66, 'uncached, 0 nops', rg2(G.uncT[0]) + ' cycles'); want(66, 'chopped, 4 nops', 'took ' + rg2(G.chopT[4]) + ' cycles');
console.log('      earliest end by probe at 0, 1, 2, 3, 4 nops: ' + Object.keys(G).map((k) => k + ' ' + [0, 1, 2, 3, 4].map((n) => G[k][n] ? Math.min(...G[k][n]) : '-').join('/')).join('; ') + '; ' + grids.length + ' logs');

// 1: every machine-id log's date, region and chip names, one set per model
const id = {}; let withDate = 0; const mi = all.filter((p) => /\/machine-id-[^/]*\.txt$/.test(p) && model(p) !== '5501 #3');
for (const p of mi) { const x = lines(p).join('\n'), g = (r) => (x.match(r) || [, '?'])[1]; const d = g(/19h,20h\): *(.+)/); if (d !== '?') withDate++; const k = model(p).replace(' #2', ''); (id[k] = id[k] || {})[[d, g(/19h,22h\): *(.+)/), g(/19h,23h\): *(.+)/), g(/19h,24h\): *(.+)/), g(/19h,25h\): *(.+)/)].join(' | ')] = ((id[k])[[d, g(/19h,22h\): *(.+)/), g(/19h,23h\): *(.+)/), g(/19h,24h\): *(.+)/), g(/19h,25h\): *(.+)/)].join(' | ')] || 0) + 1; }
for (const k in id) for (const v in id[k]) console.log('      1 ' + k + ': ' + v + '  x' + id[k][v]);
want(1, 'logs', mi.length + ' logs'); console.log('      with a date: ' + withDate);
// round 3: 48's table of whole turns, 13's shares and 29's table by what ran before
{ const T0 = (l) => Math.sqrt(89.73 + 0.0012058 * l), hit = {}; for (const p of logs('cd-seek-phase')) { const L = lines(p); for (let i = 0; i + 1 < L.length; i++) { const a = L[i].split(':'), h = L[i].match(/^([12])x from +(\d+) ([-+]) ?(\d+)/); if (!h || !/heads/.test(L[i + 1])) continue; const sp = +h[1], l = +h[2], n = Number(h[3] + h[4]), t = a[1].trim().split(/ +/), g = L[i + 1].replace(/.*heads +/, '').trim().split(/ +/);
    t.forEach((x, w) => { const [o, e] = g[w].split('/').map(Number); let at = o + w * 0.5; while (at >= 1.4) at -= T0(l); const d = n - at; const extra = Math.round((x * 1e6 * sp / 451584 - d + 1.2 - e - 1) / T0(l)); (hit[sp + ' ' + l] = hit[sp + ' ' + l] || []).push([d, extra]); }); } }
  const c = (k, a, b, f) => { const v = hit[k].filter((q) => q[0] >= a && q[0] < b); return `d ${a} to ${b}: ${com(v.filter((q) => f(q[1])).length)} of ${com(v.length)}`; };
  for (const [k, z] of [['1 1000', [[2, 11, 0], [11, 14, 1], [15, 21, -1], [-4, 0, 1]]], ['1 130462', [[2, 18, 0], [18, 21, 1], [21, 33, -1], [-11, 0, 1]]], ['2 1000', [[3, 12, 0], [12, 15, 1], [15, 21, -1], [-2, 0, 1]]], ['2 130462', [[3, 18, 0], [18, 21, 1], [22, 33, -1], [-7, 0, 1]]]]) for (const [a, b, e] of z) want(48, k, c(k, a, b, (x) => x === e)); }
{ const S = {}; let first = 0, n = 0; for (const p of logs('cd-ack-window')) { let cmd = ''; for (const l of lines(p)) { let m = l.match(/^WINDOW (\w+)/); if (m) cmd = m[1]; if (!/^ +A= *\d+ +same pass/.test(l)) continue; for (const q of l.slice(l.indexOf(':') + 1).trim().split(/ +/)) { n++; if (/^1[13]:/.test(q)) first++; } } } want(13, 'INT1 first', com(first) + ' of the ' + com(n) + ' trials'); }
{ const O = {}; for (const t of ['cd-getlocl-seek', 'cd-seek-cmd']) for (const p of logs(t)) { const d = p.slice(0, p.lastIndexOf('/')), order = Object.keys(JSON.parse(fs.readFileSync(d + '/lock.json', 'utf8'))); let prev = 'none'; for (const f of order) { if (f === p.slice(d.length + 1)) break; const b = f.split(/-SCPH|-runner|\.txt/)[0]; if (/^cd-(spinup-|boot-|getlocl-seek|ramdump)/.test(b)) prev = b.replace(/^cd-spinup-.*/, 'cd-spinup'); } const on = lines(p).some((l) => /^SeekL .*M: 3|^ +GetlocL +3/.test(l)); const c = ((O[prev] = O[prev] || {})[t] = O[prev][t] || [0, 0]); c[1]++; if (on) c[0]++; }
  const g = (k, t) => O[k][t] ? O[k][t].join(' of ') : '-'; for (const k of ['cd-spinup', 'cd-getlocl-seek', 'cd-boot-steps', 'cd-boot-read', 'cd-ramdump', 'none']) want(29, k, `| ${g(k, 'cd-getlocl-seek')} | ${g(k, 'cd-seek-cmd')} |`); }
// 48: the rule with its turns, whole times: the head reads on, or the first of three chances at the console's least time or later, or two turns later
{ const turn = (l) => Math.sqrt(89.73 + 0.0012058 * l), time = (d, t, least) => { if (d >= 1.5 && d <= t + 1.4) return d - 1.2; let v = d - 1.2; while (v < 0) v += t; while (v >= t) v -= t; return v >= least ? v : v + 1 >= least ? v + 1 : v + 2 >= least ? v + 2 : v + 2 * t; }, old = (p) => (/^SCPH-(1001|5501)\//.test(path.relative(ROOT, p).replace(/\\/g, '/')) ? 6.2 : 5.2); const got = { map: [0, 0], phase: [0, 0] }, add = (k, x, d, l, p) => { got[k][1]++; if (Math.abs(x - time(d, turn(l), old(p))) <= 0.5) got[k][0]++; };
  for (const p of logs('cd-seek-map')) if (model(p) !== '5000') for (const l of lines(p)) { const c = l.split(':'), h = c[0].match(/^1x from +(\d+) ([-+]) *(\d+) *$/); if (!h || !/head/.test(l) || +h[3] > 20) continue; const o = +h[1], to = h[2] === '-' ? o - +h[3] : o + +h[3], [x, y] = c[1].split('head'), at = y.replace(/\//g, ' ').trim().split(/ +/).map(Number); x.trim().split(/ +/).forEach((z, k) => { if (Math.abs(at[2 * k] - o) <= 5) add('map', z / 451584, to - at[2 * k], o, p); }); }
  for (const p of logs('cd-seek-phase')) if (model(p) !== '5000') { const L = lines(p); for (let i = 0; i + 1 < L.length; i++) { const c = L[i].split(':'), h = c[0].match(/^1x from +(\d+) ([-+]) *(\d+) *$/); if (!h || !/^ +heads/.test(L[i + 1])) continue; const o = +h[1], n = h[2] === '-' ? -h[3] : +h[3], g = L[i + 1].trim().split(/ +/).slice(1); c[1].trim().split(/ +/).forEach((z, k) => { let at = +g[k].split('/')[0] + k * 0.5; while (at >= 1.4) at -= turn(o); add('phase', z * 1e6 / 451584, n - at, o, p); }); } }
  want(48, 'whole times', `${com(got.map[0])} of ${com(got.map[1])} seeks of cd-seek-map and ${com(got.phase[0])} of ${com(got.phase[1])} of cd-seek-phase`); }
// 8: a Pause by whether an interrupt had come
{ const c = { ReadN: { no: [0, 0], yes: [0, 0] }, SeekL: { no: [0, 0], yes: [0, 0] } }; for (const p of logs('cd-ack-times')) { let on = '', w = ''; for (const l of lines(p)) { if (l.startsWith('PAUSE D')) on = 1; else if (/^[A-Z]/.test(l)) on = ''; if (!on) continue; if (/^ +(ReadN|SeekL):/.test(l)) w = l.trim().slice(0, 5); if (!/^ +D +\d/.test(l)) continue; const q = l.split('INT').slice(1); for (const e of q) { const k = c[w][+e.split('[')[1].split(']')[0] ? 'yes' : 'no']; k[1]++; if (e[0] === '3') k[0]++; } } }
  for (const [k, n] of [['no', 'neither had come'], ['yes', 'it had come']]) want(8, n, `| ${n} | ${com(c.ReadN[k][0])} of ${com(c.ReadN[k][1])} | ${com(c.SeekL[k][0])} of ${com(c.SeekL[k][1])} |`); }
// round 4: 29's new tests, by columns instead of patterns
{ const all3 = (w) => w.split('').every((q) => q === '3'), all5 = (w) => w.split('').every((q) => q === '5'); let mixed = 0; const see = (w) => { if (!all3(w) && !all5(w)) mixed++; return all3(w); };
  let land = 0, landOn = 0, after = 0, afterOn = 0; const place = {}, init = [0, 0], keep = {}, dead = [0, 0], five = {}; const LAND = ['readn', 'readn x2', 'readn pause init', 'reads', 'readn pause'], READS = [...LAND, 'readn stop+init'], STOPS = ['stop+init', 'readn stop+init'];
  const add = (o, k, y) => { (o[k] = o[k] || [0, 0])[1]++; if (y) o[k][0]++; };
  for (const p of logs('cd-locl-arm')) { let was = null; for (const l of lines(p)) { if (l[0] !== 'r' || !l.includes('|')) continue; const name = l.slice(6, 23).trim(), w = l.slice(l.indexOf(':') + 1, l.indexOf('|')).trim().split(' '), on = see(w.join('')); if (LAND.includes(name)) { land++; if (on) landOn++; }
    if (!READS.includes(name)) { if (was === true && name !== 'stop+init' && !['9001', '101'].includes(model(p))) { after++; if (on) afterOn++; } if (was === false && !STOPS.includes(name)) add(five, 'arm ' + model(p), on); } was = on; } }
  for (const t of ['cd-locl-arm2', 'cd-locl-arm3']) for (const p of logs(t)) { let was = null; for (const l of lines(p)) { const w = l.trim().split(/\s+/);
    if (w[0] === 'ARM') { const on = see(w[w.length - 1]); if (w[3] === 'S') add(place, w[4] + ' ' + model(p), on); else { init[1]++; if (on) init[0]++; } was = on; }
    if (w[0] === 'KEEP') { const y = see(w[w.length - 1]), x = see(w[w.length - 2]), name = l.slice(11, l.indexOf(':')).trim(); if (x) add(keep, name + ' ' + t, y); else { dead[1]++; if (!y) dead[0]++; } if (was === false && t === 'cd-locl-arm2') add(five, 'keep ' + model(p), x); was = y; } } }
  const f = (a) => (a || [0, 0]).join(' of ');
  want(29, 'after a landed read', `${landOn} of ${land} rows`); want(29, 'no read, answered before', f([afterOn, after]) + ' cases'); want(29, 'Init alone', f(init)); want(29, 'refusing before and after', f(dead) + ' rows');
  for (const [k, n] of [['00:02', '00:02:10'], ['01:00', '01:00:00'], ['04:00', '04:00:00'], ['08:00', '08:00:00'], ['15:00', '15:00:00']]) want(29, 'stopped at ' + k, `| ${n} | ${['9001', '101', '7001', '5501 #2', '7501 #2'].map((u) => f(place[k + ' ' + u])).join(' | ')} |`);
  for (const [k, n] of [['nothing', 'nothing'], ['readn cut', 'before its first sector'], ['readn cut x2', 'two such ReadNs'], ['seekp', 'a SeekP'], ['setmode', 'to the other speed and back'], ['seekl x3', 'three SeekLs'], ['readn lands', 'delivers a sector']]) want(29, k, `${n} | ${f(keep[k + ' cd-locl-arm2'])} | ${f(keep[k + ' cd-locl-arm3'])} |`);
  want(29, '15:00 on the second 5501', `${f(five['arm 5501 #2'])} and ${f(five['keep 5501 #2'])} tries`); for (const [u, n] of [['7001', 'The 7001 never did'], ['7501 #2', 'nor did the second 7501']]) want(29, '15:00, ' + u, `${n} (${f(five['arm ' + u])} and ${f(five['keep ' + u])})`);
  console.log('      15:00 on the 9001 and the 101: ' + ['arm 9001', 'arm 101', 'keep 9001', 'keep 101'].map((k) => f(five[k])).join(', ')); if (mixed) { bad++; console.log('OTHER 29 rows with answers and refusals mixed: ' + mixed); } else { ok++; console.log('same  29 no row mixes answers and refusals'); } }
// 63: the table each run of cd-2x-burned prints at its end
{ const sum = (p) => { const r = { one: [], two: [], first: [] }; let part = null; for (const l of lines(p)) { if (l.startsWith(' the survey')) part = 'first'; else if (l.startsWith(' the places')) part = 'places'; if (!part || !/^  \d\d:\d\d:\d\d /.test(l)) continue; const w = l.trim().split(/\s+/); if (part === 'first') { if (w[1] === '2x') r.first.push(Number(w[2])); continue; } if (w[1] === '1x') r.one.push(Number(w[2])); const k = w.indexOf('2x'); if (k > 0 && /^\d+$/.test(w[k + 1])) r.two.push(Number(w[k + 1])); } return [r]; };
  const B = by(logs('cd-2x-burned'), sum); for (const u of Object.keys(B)) { const j = (k) => B[u].flatMap((r) => r[k]), a = j('one'), b = j('two'), c = j('first'); if (!a.length) continue; const n = (v, f) => v.length ? `${v.filter(f).length} of ${v.length}` : '-'; want(63, u, `| ${u} | ${n(a, (x) => x === 20)} | ${n(b, (x) => x >= 340)} | ${b.length ? Math.min(...b) + ' - ' + Math.max(...b) : '-'} | ${n(c, (x) => x === 5)} |`); } }

// 70: the waits of each repeat, from the P, S and R rows
{ const menu = [], level = [], mr = [], lr = []; for (const p of logs('cd-doom-load')) for (const rep of lines(p).join('\n').split(/\nrepeat /).slice(1)) { let past = false, w = [0, 0], rd = [0, 0], fail = false; for (const l of rep.split('\nsteps that failed')[0].split('\n')) { const t = l.trim().split(/\s+/); if (!/^[PSR]$/.test(t[0]) || !l.startsWith('  ')) continue; const nums = t.slice(1).filter((x) => /^\d+$/.test(x)).map(Number); const i = past ? 1 : 0; if (t[0] === 'R') { const [first, rest] = nums.slice(-2); if (!first) fail = true; w[i] += first; rd[i] += rest; } else { if (!nums.at(-1)) fail = true; w[i] += nums.at(-1); } if (t[0] === 'S') past = true; } if (!fail) { menu.push(w[0]); level.push(w[1]); mr.push(rd[0]); lr.push(rd[1]); } }
  const s = (v) => com(v / 33868800, 2), t = (a) => `${s(med(a))} s (${s(mm(a)[0])} - ${s(mm(a)[1])})`; console.log('      70: ' + menu.length + ' repeats'); want(70, 'menu, waits', t(menu)); want(70, 'level, waits', t(level)); want(70, 'sectors after the first', `${s(med(mr))} and ${s(med(lr))} s`); }

// 58: what came first at the second sector, by the first byte taken: 44h is the double-speed disc (each sector 'D' + its LBA), 60h The X-Files
{ const C = {}, DISC = { 44: [['44', '40', '9c', '00'], '44 10 00 00'], 60: [['60', '01', '01', '80'], '01 43 44 30'] }; for (const p of logs('cd-firstread2')) { let c = '', taken = []; for (const l of lines(p)) { const h = l.match(/^([A-J]) /); if (h) { c = h[1]; taken = []; } const t = l.match(/first bytes taken: (.*)$/); if (t) taken = t[1].trim().split(' ').filter(Boolean); const b = l.match(/bytes ((?:[0-9a-f]{2} ?)+)$/); if (!b || !taken.length || c === 'I') continue; const [A, N] = DISC[taken[0]]; const o = (C[c] = C[c] || [0, 0, 0]); o[2]++; const old = A.slice(taken.length).join(' '); if (b[1].startsWith(N)) o[1]++; else if (old && b[1].startsWith(old)) o[0]++; } }
  console.log('      58, old / new / all by case: ' + JSON.stringify(C)); for (const [k, n] of [['F', 'Init, bit written 1 again'], ['G', 'no Init, bit written 1 again'], ['J', 'Init, bit not written']]) if (C[k]) want(58, k, `| ${n} | ${C[k][0]} of ${C[k][2]} |`); if (C.H) want(58, 'H', `| ${C.H[1]} of ${C.H[2]} |`); }

// 5: slow INT5s and slow Getstats after them
{ let a = 0, b = 0, n = 0; for (const p of logs('cd-init-args')) for (const l of lines(p)) { const m = l.match(/(\d+) of 256/); if (!m) continue; if (l.includes('Init refused, to INT5')) { a += Number(l.match(/over 3\.5 ms\s+(\d+)/)[1]); n += 256; } else if (l.includes('then Nop, to INT3')) b += Number(l.match(/over 3\.5 ms\s+(\d+)/)[1]); } want(5, 'slow INT5s', `${a} of these INT5s`); want(5, 'slow Getstats', `in ${b} trials`); want(5, 'trials', com(n) + ' trials'); }

// 50: seeks of hops only and seeks with a sled move, by the distance in tracks and the first place away from the start
{ const turn = (l) => Math.sqrt(89.73 + 0.0012058 * Math.max(l, 0)), track = (l) => 2 * turn(l) / 0.0012058, clock = (s) => (Number(s.slice(0, 2)) * 60 + Number(s.slice(3))) * 75 - 150;
  for (const t of ['cd-seek-coast', 'cd-seek-mid', 'cd-seek-long', 'cd-seek-far']) { let near = 0, slip = 0, far = 0, sled = 0; const land = []; for (const p of logs(t)) for (const l of lines(p)) { let from, to; const a = l.match(/^[12]x +from +(\d+) ([-+]) *(\d+) /), b = l.match(/^[12]x[LP]? (\d\d:\d\d) -> (\d\d:\d\d)/); if (a) { from = Number(a[1]); to = a[2] === '-' ? from - a[3] : from + Number(a[3]); } else if (b) { from = clock(b[1]); to = clock(b[2]); } else continue;
      const way = Math.abs(track(to) - track(from)); let at = null; for (const w of l.split(' ')) { const c = w.split(':'); if (c.length !== 2 || !/^\d+\.\d\d$/.test(c[0]) || !/^-?\d+$/.test(c[1])) continue; const here = track(to + Number(c[1])); if (Math.abs(here - track(from)) > 12) { at = here; break; } } if (at === null) continue; const big = Math.abs(at - track(from)) > 200;
      if (way < 800) { near++; if (big) slip++; } else { far++; if (big) { sled++; land.push(to > from ? track(to) - at : at - track(to)); } } }
    if (near) want(50, t + ', up to 800 tracks', `${com(slip)} of ${com(near)}`); if (land.length < far) want(50, t + ', longer', `${com(sled)} of ${com(far)}`); want(50, t + ', short', `${com(land.filter((v) => v > 20).length)} of ${com(land.length)} | ${com(land.filter((v) => v < -20).length)} |`); } }
// 64, 65, 71: per trial, per row, per Getstat
{ let a = [0, 0], u = [0, 0]; for (const p of logs('cd-setmode-race')) for (const l of lines(p)) if (l.startsWith('pass ')) for (const w of l.split(' ').slice(2)) { const [d, k] = w.split('/'); if (k === undefined) continue; const z = d === '--' ? u : a; z[1]++; if (k === 'ok') z[0]++; } want(64, 'answered', `${a[0]} of ${a[1]} trials`); want(64, 'not answered', `In ${u[1]} trials it had not. There the ReadS read in ${u[0]}`);
  let shown = 0, ahead = 0; const n = { 1: [], 2: [] }, end = { 1: [], 2: [] }; for (const p of logs('cd-pausewin')) for (const l of lines(p)) { if (!/^[12]X: /.test(l)) continue; const [head, slow, moves] = l.split(';'); n[l[0]].push(Number(head.split(' ')[1])); let top = 0, when = 0; for (const w of slow.trim().split(' ').slice(1)) { const q = w.split(/[k/:]+/).map(Number); if (q[1] > top) { top = q[1]; when = q[0]; } } end[l[0]].push(when);
    let last = null; for (const w of moves.trim().split(' ').slice(1)) { const [k, s] = w.split('k:').map(Number); if (last !== null && s < last) { shown++; if (when < k) ahead++; break; } last = s; } }
  want(65, 'the longest wait before the jump', `${ahead} of the ${shown} rows`); want(65, 'GetlocPs', `${mm(n[2])[0]} to ${mm(n[2])[1]} fit in at 2x and ${mm(n[1])[0]} to ${mm(n[1])[1]} at 1x`); want(65, 'its end', `${med(end[2])}k cycles after the INT2 at 2x (median; ${mm(end[2])[0]}k to ${mm(end[2])[1]}k) and ${med(end[1])}k at 1x`);
  const G = {}; for (const p of logs('cd-gameday')) { const fam = ['7501', '7502', '9001'].includes(model(p)) ? 'new' : 'old'; let k = ''; for (const l of lines(p)) { if (/^[A-Z] /.test(l)) k = l[0]; for (const w of l.split('[').slice(1)) { const s = w.split(' ')[1]; const z = G[fam + k] = G[fam + k] || [0, 0]; z[1]++; if (s === 's82') z[0]++; } } } want(71, 'Play goes on', `${G.oldP[0]} of the ${G.oldP[1]} Getstats`); want(71, 'Play is held', `${G.newP[0]} of ${G.newP[1]} read 82h`); want(71, 'the control', `(${G.newC[0]} of ${G.newC[1]})`); }
// 35: every INT2 by itself, by unit
{ const V = {}, U = {}; for (const p of logs('cd-speed')) { let k = ''; for (const l of lines(p)) { if (/^[A-Z]/.test(l)) k = l.startsWith('SEEK SINGLE') ? 'up' : l.startsWith('SEEK DOUBLE') ? 'down' : ''; const w = l.trim().split(/ +/); if (!k || w[0] !== 'D') continue; for (const v of w.slice(2, 4)) if (!v.includes('/')) { const ms = Number(v) / 33868.8 + Number(w[1]); (V[k + w[1]] = V[k + w[1]] || []).push(ms); } } }
  for (const d of ['50', '100', '150', '200', '300', '400', '500', '600', '700', '800', '1000', '1500']) { const a = com(med(V['up' + d]), 0), b = com(med(V['down' + d]), 0); const y = new RegExp('\\| ' + com(Number(d)) + ' \\| ' + a + ' \\([^)]*\\) \\| ' + b + ' \\(').test(text(35)); y ? ok++ : bad++; console.log(`${y ? 'same ' : 'OTHER'} 35 ${d} ms: ${a} and ${b}`); } }

console.log(`\n${ok} the same, ${bad} other`);
