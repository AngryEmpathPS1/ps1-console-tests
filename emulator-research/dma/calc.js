'use strict';
// Readers of the public logs for build.js and check.js: text of one log, recipe -> [{ v, line, src }].
const lazy = {}; const lib = (n) => (lazy[n] ??= require('./' + n + '.js'));
const CALC = {}; const at = (L, i, v) => ({ v, line: i + 1, src: L[i].trim().slice(0, 160) });
// decoded bytes against the rules (decoded.js): a = [bytes | wrong, kinds joined by +, or all]
const MEMO = {}; CALC.dec = (t, r, info) => { const key = r.test + info.p, c = (MEMO[key] ??= (() => { const k = {}; for (const x of lib('decoded').cells(r.test, t)) { const q = (k[x.kind] ??= [0, 0]); x.want.forEach((v, i) => { q[0]++; q[1] += x.got[i] !== v; }); } return k; })());
  let n = 0, any = false; for (const k in c) if (r.a[1] === 'all' || r.a[1].split('+').includes(k)) { any = true; n += c[k][r.a[0] === 'wrong' ? 1 : 0]; } return any ? [{ v: n }] : []; };
// how many lines match: a = [pattern]
CALC.grep = (t, r) => { const re = new RegExp(r.a[0]), L = t.split('\n'), i = L.findIndex((x) => re.test(x)); return [i < 0 ? { v: 0 } : at(L, i, 1)]; };
CALC.nlines = (t, r) => { const re = new RegExp(r.a[0]); return [{ v: t.split('\n').filter((x) => re.test(x)).length }]; };
// lines that match a pattern and differ from the first SCPH-7001 log's lines at the same place; 'lines' counts them
const REF = {}; CALC.same = (t, r) => { const E = lib('engine'), re = new RegExp(r.a[0]), pick = (x) => x.split('\n').map((s) => s.trim()).filter((s) => re.test(s)); const a = (REF[r.test + r.a[0]] ??= pick(E.text(E.logs(r.test, { units: ['7001'] })[0]))), b = pick(t); return [{ v: r.a[1] === 'lines' ? b.length : b.filter((x, i) => x !== a[i]).length }]; };
// mdec-time2: a row's IN, OUT1 or END by its name (blanks made one); slope: cycles a macroblock or block between two sizes of the same kind
const T2 = (t) => { const L = t.split('\n'), o = {}; L.forEach((l, i) => { const m = /^  (.*?)\s+(?:in \d+\/\d+\s+)?IN +(\d+) +OUT1 +(\d+) +END +(\d+)/.exec(l); if (m) o[m[1].replace(/\s+/g, ' ').trim()] = { i, IN: +m[2], OUT1: +m[3], END: +m[4] }; }); return { L, o }; };
CALC.t2 = (t, r) => { const { L, o } = T2(t), re = new RegExp('^(?:' + r.a[0] + ')$'); return Object.entries(o).filter(([k]) => re.test(k)).map(([, x]) => at(L, x.i, x[r.a[1]])); };
CALC.t2slope = (t, r) => { const { o } = T2(t), [kind, depth, a, b] = r.a, u = /mono/.test(depth) ? ' blk ' : ' MB ', A = o[kind + ' ' + a + u + depth], B = o[kind + ' ' + b + u + depth]; return A && B ? [{ v: (B.END - A.END) / (b - a) }] : []; };
// a line of numbers behind a label: the values from place i to j
CALC.list = (t, r) => { const L = t.split('\n'), re = new RegExp(r.a[0]), i = L.findIndex((x) => re.test(x)); if (i < 0) return []; return L[i].replace(re, '').trim().split(/\s+/).map(Number).slice(r.a[1], r.a[2]).map((v) => at(L, i, v)); };
// mdec-reset2: the largest N lost or the smallest N kept in a column (en | cmd); every N is one row
CALC.reset2 = (t, r) => { const want = { en: /^b004001f$/, cmd: /^a004001f$/ }[r.a[0]], col = { en: 3, cmd: 4 }[r.a[0]]; const R = []; t.split('\n').forEach((l) => { const m = l.trim().split(/\s+/); if (/^\d+$/.test(m[0]) && m.length === 6) R.push([+m[0], want.test(m[col])]); }); if (!R.length) return []; return [{ v: r.a[1] === 'kept' ? Math.min(...R.filter((x) => x[1]).map((x) => x[0])) : Math.max(...R.filter((x) => !x[1]).map((x) => x[0])) }]; };
// mdec-reset4 and -reset7: over the states, tries kept or taken at gap g (3 + N cycles)
CALC.gap = (t, r) => { const g = r.a[0] - 3, out = []; if (r.test === 'mdec-reset4') t.split('\n').forEach((l) => { const m = l.trim().split(/\s+/); if (m.length === 4 && /^[\da-f]{8}$/.test(m[3]) && +m[0] === g) out.push({ v: +m[1] }, { v: +m[2] }); }); else for (const m of t.matchAll(/^ (?:kept|took) (\d{64})/gm)) out.push({ v: +m[1][g] }); return out; };
// how many of a test's rows (lines matching a) hold b
CALC.rows = (t, r) => { const a = new RegExp(r.a[0]), b = new RegExp(r.a[1]); const L = t.split('\n').filter((x) => a.test(x)); return L.length ? [{ v: L.filter((x) => b.test(x)).length }] : []; };
// finding M51 (glitch.js): a = [ways, next | own | tell | bad]
CALC.g24 = (t, r) => { const W = lib('glitch').ways(t), re = new RegExp('^(?:' + r.a[0] + ')$'); let n = 0, any = 0; for (const w in W) if (w !== 'other' && re.test(w)) { any++; for (const c of W[w]) if (r.a[1] === 'bad' ? (!c.own && !c.next) || !c.high : c.tell && (r.a[1] === 'tell' || c[r.a[1]])) n++; } return any ? [{ v: r.a[1] === 'bad' ? n + W.other : n }] : []; };
// finding M59 (parity.js): blocks since the reset, even or odd, and whether the next block came out right
CALC.parity = (t, r) => !/^\s+\d+ (?:control|DC|AC)/m.test(t) ? [] : [{ v: lib('parity').read(r.test, t, r.a[0]) }];
// mdec-phgate8: the words put out against 16 a block (8 bpp) and 32 a luma block (15 bpp) of the blocks the buffer holds
CALC.fill = (t, r) => { let n = 0, hit = 0; for (const m of t.matchAll(/^(m8|c15) F(\d+): n (\d+)/gm)) { const F = +m[2]; let w = 16 * F; if (m[1] === 'c15') { w = 0; for (let i = 0; i < F; i++) if (i % 6 > 1) w += 32; } n++; hit += w === +m[3]; } return n ? [{ v: r.a[0] === 'hit' ? hit : n }] : []; };
// finding M58: words the status still waits for in a hung run: a = [the run's name part]. The name stands on the line behind the status (mdec-time2) or before it (mdec-mono-dma)
CALC.missing = (t, r) => { const L = t.split('\n'), out = []; L.forEach((l, i) => { const m = /STUCK at \w+: MDEC [0-9a-f]{4}([0-9a-f]{4}) DMA0 00000201/.exec(l); if (m && (L[r.test === 'mdec-time2' ? i + 1 : i - 1] + ' ').includes(r.a[0] + ' ')) out.push(at(L, i, parseInt(m[1], 16) + 1)); }); return out; };
// mdec-dma01 against finding D44's rule: a = [n | ok], timer rows; plat: a = [row pattern, place, T | from | to]
CALC.d44 = (t, r) => { const s = lib('dma01').score(t); return s.n ? [{ v: s[r.a[0]] }] : []; };
CALC.plat = (t, r) => { const o = lib('dma01').rows(t), re = new RegExp('^(?:' + r.a[0] + ')$'); return Object.keys(o).filter((k) => re.test(k) && o[k][r.a[1]]).map((k) => ({ v: o[k][r.a[1]][r.a[2]] })); };
// who went first (tie.js): a = [set | equal, n | ok]; dma-tie6 behind an OTC or alone: a = [set | equal, alone | otc, n | ok]
CALC.tie24 = (t, r) => { const x = lib('tie').p24(t).filter((q) => /[24]/.test(q.prio) === (r.a[0] === 'set')); return x.length ? [{ v: r.a[1] === 'n' ? x.length : x.filter((q) => q.first === (r.a[0] === 'set' ? +q.prio : 6 - q.last)).length }] : []; };
CALC.tie6 = (t, r) => { const x = lib('tie').t6(t).filter((q) => (q.pr !== 'eq') === (r.a[0] === 'set') && !!q.N === (r.a[1] === 'otc')); return x.length ? [{ v: r.a[2] === 'n' ? x.length : x.filter((q) => q.first === (q.pr === 'eq' ? (q.last === q.a ? q.b : q.a) : q.pr === 'a>b' ? q.a : q.b)).length }] : []; };
// ps1-tests' dma/chopping: cycles a piece beyond its words and its CPU window; a = [words, clocks]
CALC.chop = (t, r) => { const m = new RegExp('dmaWindow: +' + r.a[0] + ' words, cpuWindow: +' + r.a[1] + ' clks \\.\\.\\. took +(\\d+)').exec(t); return m ? [{ v: +m[1] / (2048 / r.a[0]) - r.a[0] - r.a[1] }] : []; };
// gpu-dma-hold: blocks of a[0] words, a register (io) or RAM: d = cycles between two answers, len = how many of the read's places give one answer (whole runs only)
CALC.hold = (t, r) => { const out = []; t.split('\n').forEach((l) => { const m = /^(\d+) (\w+) (\d+) \(off \d+\): (.*)$/.exec(l); if (!m || +m[1] !== +r.a[0] || (m[2] === 'RAM') !== (r.a[1] === 'RAM')) return; const T = m[4].trim().split(' ').map(Number), pl = []; for (let i = 0; i < T.length;) { let j = i; while (T[j + 1] === T[i]) j++; if (j - i >= 3) pl.push([T[i], j - i + 1]); i = j + 1; }
  for (let k = 1; k < pl.length; k++) if (r.a[2] === 'd') out.push({ v: pl[k][0] - pl[k - 1][0] }); else if (k < pl.length - 1) out.push({ v: pl[k][1] }); }); return out; };
// gpu-dma-rowburst: the shortest time of a transfer kind (B, S, O) that crosses a 1 KB row after O words
CALC.row = (t, r) => { const v = [...t.matchAll(/^R (\w) +(\d+) +(\d+) +(\d+)/gm)].filter((m) => m[1] === r.a[0] && +m[2] === +r.a[1]).map((m) => +m[4]); return v.length ? [{ v: Math.min(...v) }] : []; };
CALC.rowslow = (t, r) => { const v = [...t.matchAll(/^R (\w) +(\d+) +(\d+) +(\d+)/gm)].filter((m) => m[1] === r.a[0] && +m[2] === +r.a[1]).map((m) => +m[4]); const lo = Math.min(...v); return v.filter((x) => x > lo).map((x) => ({ v: x - lo })); };
// mdec-dma01's refresh row for one DMA0 block of 32 words: the least or the most T over the 256 phases
CALC.frow = (t, r) => { const m = /^F in C 0>1 bs 32\/32 K 8 T st \w+: (.*)$/m.exec(t); if (!m) return []; const v = m[1].trim().split(/\s+/).map((x) => +x.split(':')[1]); return [{ v: Math[r.a[0]](...v) }]; };
// mdec-color on the SCPH-1000 (lost1000.js): the cells of the sweeps that ran, decoded with the input words at place a[0] of every 32 left out (-1: none); a[1] = wrong | bytes
CALC.lost = (t, r) => { const c = lib('lost1000').color(r.a[0], t); return [{ v: r.a[1] === 'bytes' ? c.length : lib('lost1000').bad(c) }]; };
// findings D42 and D44 as one program (bus.js): a = [kind of row | all, ok | n]
CALC.bus = (t, r) => { const c = lib('bus').score(r.test, t); let n = 0, any = false; for (const k in c) if (r.a[0] === 'all' || k === r.a[0]) { any = true; n += c[k][r.a[1] === 'ok' ? 0 : 1]; } return any ? [{ v: n }] : []; };
// hwtests/fuzz-mdec (fuzzmdec.js): a = [mono | colour | signed 24 | ... | all, ok | n]; a log of an older build has other pictures and gives nothing
const FZ = {}; CALC.fuzz = (t, r, info) => { const s = (FZ[info.p] ??= lib('fuzzmdec').score(t) || {}); return s[r.a[0]] ? [{ v: s[r.a[0]][r.a[1] === 'ok' ? 0 : 1] }] : []; };
// a = [128 | 255, blocks | bytes | text | the rule's offset]
const MX = {}; CALC.mixed = (t, r, info) => { const c = (MX[r.test + info.p] ??= lib('parity').mixed(r.test, t)).filter((x) => x.flat === +r.a[0]), k = r.a[1]; return c.length ? [{ v: k === 'blocks' ? c.length : k === 'bytes' ? c.length * 32 : c.reduce((e, x) => e + (/^(text|whole|row0|zig|byplace)$/.test(k) ? x[k] : x.wrong[k]), 0) }] : []; };
// fuzz-mdec's older builds: [pictures printed that are ours too, of these right]
CALC.fuzzold = (t, r) => { const Z = lib('fuzzmdec'), L = Z.lines(t), P = Z.pictures(); let n = 0, ok = 0; for (const id in L) if (P[id] && P[id].cmd === L[id].cmd) { n++; if (Z.hash(Z.bytes(P[id])) === L[id].hash) ok++; } return n ? [{ v: r.a[0] === 'ok' ? ok : r.a[0] === 'n' ? n : Object.keys(L).length }] : []; };
// mdec-ptab: its printed rows that are the same as in the log made right behind mdec-pad, before the power went off; a = [same | rows]
CALC.ptab = (t, r) => { const E = require('./engine.js'), R = (x) => x.split('\n').map((l) => l.trimEnd()).filter((l) => /^[CDAZ] /.test(l)), a = R(t), b = R(E.text(E.logs('mdec-ptab', { path: 'afterpad' })[0])); return [{ v: r.a[0] === 'rows' ? a.length : a.filter((l, i) => l === b[i]).length }]; };
// oddbuf.js's score: a = [its field, the place in the list]; a field 'rows Y2' or 'cr first' goes one deeper
const OB = {}; CALC.odd = (t, r, info) => { const s = (OB[r.test + info.p] ??= lib('oddbuf').score(t)), [f, k] = r.a[0].split(/ (.*)/s), v = k ? s[f][k] : s[f]; return v === undefined ? [] : [{ v: Array.isArray(v) ? v[+r.a[1]] : v }]; };
// oddbuf.js's race: a = [y3 | single | froms, the field]
const RC = {}; CALC.race = (t, r, info) => { const s = (RC[r.test + info.p] ??= lib('oddbuf').race(t)); return [{ v: s[r.a[0]][r.a[1]] }]; };
// the race's clock on the short blocks: of rows 0 to 3 of each judged place, those in which the one coefficient behind the DC would come out old where the mixture has it new, or the other way; a = [cycles a place, cycles behind row 0's begin, wrong | rows]
CALC.short = (t, r) => { let n = 0, e = 0; for (const c of lib('parity').mixed(r.test, t).filter((x) => x.flat === 128)) { const p = c.place, i = 16 * ((p & 7) >> 1) + 2 * (p >> 3); for (let y = 0; y < 4; y++) { n++; if ((p < (64 * y + i - r.a[1]) / r.a[0]) !== (p < (y ? 16 * y - 2 : 0))) e++; } } return n ? [{ v: r.a[2] === 'rows' ? n : e }] : []; };
CALC.ring = (t, r) => { const g = lib('parity').ring(t); return g ? [{ v: g[r.a[0]] }] : []; };
// dma-arb, DMA2's section: cycles a turn during the upload: the last look that was still busy, over the turns done by then (all but the last); a = [kind of work, units a turn]
CALC.turn = (t, r) => { const g = t.slice(t.indexOf('GPU (DMA2)')).split('SPU (DMA4)')[0], m = new RegExp('^  ' + r.a[0] + ' +' + r.a[1] + ' +(\\d+) - +\\d+ +[+-]?\\d+ +(\\d+) +\\d+', 'm').exec(g); return m ? [{ v: +m[1] / (+m[2] - 1) }] : []; };
// dma-tie24, DMA2 stored first with four blocks, DMA4 with one, no RAM load: where DMA4's block comes, by the number of no-ops between the two stores; a = [0-3 | 4-12 (DMA2 the better) | other (2 to 12), second | third | n].
// DMA2's flag f comes 16 cycles into its first block, so f - 16 is that block's start; DMA4's block starts 23 behind it when it is second, 23 + 26 when it is third
CALC.tie24s = (t, r) => { let n = 0, hit = 0; for (const m of t.matchAll(/^G 2 (\S) 0 4 1 \d+ : (.*)$/gm)) m[2].split(',').forEach((c, d) => { const q = /^\s*(-?\d+) (-?\d+) f(-?\d+)/.exec(c), k = m[1] === '2' ? (d < 4 ? '0-3' : '4-12') : d < 2 ? '' : 'other'; if (!q || k !== r.a[0]) return; const at = +q[2] - (+q[3] - 16); n++; if (Math.abs(at - { second: 23, third: 49 }[r.a[1]]) <= 10) hit++; if (process.env.SHOW) console.log(m[0].slice(0, 14), d, at); }); return n ? [{ v: r.a[1] === 'n' ? n : hit }] : []; };
// mdec-phgate38, -40 and -41 (tailcache.js): a = [F | G | all, field]; most: the largest K lost with all code cached; n: the cached rows with a table alone in front of the command, ok: those of them the CPU chapter's store rules get right; miss: rows with a line missing
CALC.tail = (t, r) => { const R = lib('tailcache').rows(r.test, t).filter((x) => r.a[0] === 'all' || x[1] === r.a[0]), W = R.filter((x) => x[3] && x[4] !== 'other'); return [{ v: { most: Math.max(...W.filter((x) => x[4] === 'lost').map((x) => x[2])), n: W.length, ok: W.filter(lib('tailcache').fits).length, miss: R.filter((x) => !x[3]).length }[r.a[1]] }]; };
// mdec-drawn (drawn.js): a = [the number's name in pick(), its place]
const DR = {}; CALC.drawn = (t, r, info) => [{ v: lib('drawn').pick((DR[info.p] ??= lib('drawn').score(t)), r.a[0], +r.a[1]) }];
// mdec-racedma (racedma.js): a = [part, start | none | col, 0 words / 1 wrong] or [goes, dense | rest], [first, part, begin of a dense command's first place]: wrong words, [begins, a begin | all]: goes of dense commands whose hash that begin gives
const RD = {}; CALC.rdma = (t, r, info) => { const D = lib('racedma'); return [{ v: r.a[0] === 'goes' ? D.goes(t, r.a[1]) : r.a[0] === 'first' ? D.first(t, r.a[1], r.a[2])[1] : r.a[0] === 'begins' ? Object.values(D.begins(t)).filter((v) => r.a[1] === 'all' || v.includes(+r.a[1])).length : (RD[info.p + r.a[0] + r.a[1]] ??= D.score(t, r.a[0], r.a[1]))[+r.a[2]] }]; };
// the short blocks' rows (CALC.short) with 4 cycles a place: the least wrong of any start from 0 to 200
CALC.short4 = (t, r) => { const v = []; for (let b = 0; b <= 200; b++) { const x = CALC.short(t, { test: r.test, a: [4, b, 'wrong'] }); if (!x.length) return []; v.push(x[0].v); } return [{ v: Math.min(...v) }]; };
// mdec-racedraw, -racedraw2 (chunks.js): a = [rows | ok | frozen (without the step of the full block) | norace | place | tail]: rows that can be judged, and those right
const CH = {}; CALC.chunk = (t, r, info) => { const o = { frozen: { full: 0 }, norace: { race: 0 }, place: { arrival: 0 }, tail: { tail: 1, chunk: 41 } }[r.a[0]] || {}, s = (CH[info.p + JSON.stringify(o)] ??= lib('chunks').score(r.test, t, o)).filter((x) => x.ok !== null); return [{ v: r.a[0] === 'rows' ? s.length : s.filter((x) => x.ok).length }]; };
// their T lines: a = [kinds joined by +, n]: when DMA0's block n + 1 is seen, behind the first
CALC.dma0 = (t, r) => String(r.a[0]).split('+').flatMap((k) => lib('chunks').dma0(t, k, +r.a[1])).map((v) => ({ v }));
module.exports = CALC;
