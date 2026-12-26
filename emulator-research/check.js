// Checks every number of a findings chapter against the public console logs.
//
//   node check.js [cd] [gpu] [spu] [cpu] [io] [dma] [time] [gte] [system] [together] [path of another checkout] [--all]     in this folder; the checkout is the folder above it. Without a chapter: every chapter that has a json file
//
// Needs beside it: cd.json, cd.md, gpu.json, gpu.md, spu.json, spu.md, cpu.json, cpu.md, io.json, io.md, dma.json, dma.md, time.json, time.md, gte.json, gte.md, system.json, system.md, engine.js (which log belongs to which console and disc), lint.js, and the readers for tests whose rows need more than a regular expression: calc.js for the CD chapter, gpu/ for the drawing chapter, spu/ for the sound chapter, cpu/ for the CPU chapter, io/ for the chapter on the ports, dma/ for the chapter on DMA and the MDEC, time/ for the one on timers and screen timing, gte/ for the one on the GTE, system/ for the one on the consoles themselves.
// Prints WRONG / MISSING / NOTE lines and a table of counts (--all prints the OK ones too). Exit code 1 if anything is WRONG or MISSING.
//
// The kinds of number in a chapter's json, and what is checked:
//   measured   Recomputed from the logs by the recipe, rounded as shown, compared with the text. If one line holds it (min, max, median), that line of that log must be the quoted one.
//   value      The exact `value` beside a measured or rounded number, the one for programs: compared with the recomputed one.
//   rounded    A round number in the text ("about 8,300"): the recomputed value must lie within the stated tolerance.
//   runs       An evidence line: the logs are counted again, console by console.
//   sure       Units and logs of a finding: counted again over its evidence lines.
//   quote      Words of a log: `in_logs` logs of the test must have a line that matches `match`; the quoted line is compared.
//   omitted    Logs of a finding's tests that no number uses: every one must be in the finding's `omitted` list with a reason, and none may be both.
//   calc       Arithmetic on numbers shown elsewhere in the finding: done again.
//   spx        A number psx-spx gives in hexadecimal: converted again, and looked up in the text if a copy of it lies in the checkout as psx-spx.txt.
//   plain line Every finding has a line in everyday words (`plain`; not in every chapter yet), and the consoles its `differs` names have logs in it. The words themselves are not checked.
//   by console  Each finding console by console (spu.json only): units, logs and tests counted again, and each unit's own numbers taken out of its logs again.
//   setting    A setting, limit or definition typed by hand. Not a measurement. Looked up in the test's source and logs; what is not there is printed as NOTE.
//   param       A count somebody made by hand (cpu.json only). Listed, not checked here.
//   old page / emulator source   Quoted from the page of 2026-11-19, or read in an emulator's source. Listed, not checked here.
// NEW: a log of a test the page cites that was added to the checkout after the page was written. It is counted and not used (--all lists them).
// NOTE: a setting typed by hand that the test's source and first logs do not hold in that form. Not an error.
// After that every numeral of the page must be one of its finding's numbers (lint.js).
//
// A recipe (data, no code):
//   test            the test; logs are consoles/**/<test>-*.txt, and for tests between two consoles two-consoles/<session>/<test>-*.txt
//   units / not     only / without these consoles ('5501 #2' is the second unit); disc: only logs that ran on this disc; path / notpath: a regular expression on the log's path
//   re, g, all      the regular expression on a line, which group(s) hold the value, whether it may match several times in one line
//   hdr, sec, same  only lines in the section whose heading matches sec (headings match hdr, or start in column 1); same: the heading line counts too
//   calc, a         instead of re: the named reader in calc.js (gpu/calc.js, spu/calc.js, cpu/calc.js, io/calc.js, dma/calc.js, time/calc.js, gte/calc.js, system/calc.js) and its arguments
//   stored      A count of wrong bytes under a changed rule (dma.json only), too slow to make here: taken from dma/variants.json. That file's own hash, and the programs and logs it was counted from, must still be the same. `node dma/variants.js` makes it.
//   keep            only values in [lo, hi]
//   agg             min max mean median sd sum count, count>X count=X, pct>X (percent of the values), qNN (value at NN percent), runs, units, step (gpu only: the runs' lists side by side, largest less smallest at each place, then the mean),
//                   fitA fitB fitrms fitmax fitn: least squares of turn^2 = A + B x LBA
//   per, over       take agg within each unit (or run) first, then `over` of those
//   div, add, dig   divide, add, digits after the point
const fs = require('fs'), path = require('path');
const ALL = process.argv.includes('--all'), given = process.argv.slice(2).filter((x) => x !== '--all'), isChapter = (x) => /^\w+$/.test(x) && fs.existsSync(path.join(__dirname, x + '.json'));
const chapters = given.filter(isChapter), args = [chapters[0], given.find((x) => !isChapter(x))];
if (args[1] && !fs.existsSync(path.join(args[1], 'consoles'))) { console.log(args[1] + ': neither a chapter in this folder nor a checkout (a folder with consoles/ in it)'); process.exit(1); }
if (!fs.existsSync(path.join(args[1] || process.env.PS1_CONSOLE_TESTS || path.join(__dirname, '..'), 'consoles'))) { console.log('The logs are not here: this script needs the whole repository around it, with the folder consoles/ beside the folder it lies in. Or give it the path of a checkout: node check.js <path>'); process.exit(1); }
if (!chapters.length && !['cd', 'gpu', 'spu', 'cpu', 'io', 'dma', 'time', 'gte', 'system', 'together'].some(isChapter)) { console.log('No chapter in this folder: no cd.json, no gpu.json, no spu.json, no cpu.json, no io.json, no dma.json, no time.json, no gte.json, no system.json.'); process.exit(1); }
if (chapters.length !== 1) { // one process a chapter: they share no state
  const all = chapters.length ? chapters : ['cd', 'gpu', 'spu', 'cpu', 'io', 'dma', 'time', 'gte', 'system', 'together'].filter(isChapter); let code = 0;
  for (const c of all) { const r = require('child_process').spawnSync(process.execPath, [__filename, c, ...(args[1] ? [args[1]] : []), ...(ALL ? ['--all'] : [])], { stdio: 'inherit' }); if (r.status !== 0) code = 1; }
  process.exit(code);
}
if (args[0] === 'together') { // the page written from the other chapters: no logs to count, its numbers must stand in the findings it names (together/check.js)
  const r = require('child_process').spawnSync(process.execPath, [path.join(__dirname, 'together', 'check.js'), ...(args[1] ? ['--hwtests=' + path.join(args[1], 'hwtests')] : [])], { encoding: 'utf8' }); process.stdout.write('together.md against the other chapters:\n' + r.stdout + r.stderr); console.log(r.status === 0 ? 'everything OK' : 'WRONG or MISSING, see above'); process.exit(r.status === 0 ? 0 : 1);
}
if (args[1]) process.env.PS1_CONSOLE_TESTS = args[1];
const NAME = args[0], E = require('./engine.js').as(NAME), lint = require('./lint.js'), D = __dirname + '/';
const J = JSON.parse(fs.readFileSync(D + NAME + '.json', 'utf8')), page = fs.readFileSync(D + NAME + '.md', 'utf8').replace(/\r/g, '');
const lineOf = (l) => { try { return E.text(l.log).split('\n')[l.n - 1]; } catch (e) { if (e.code !== 'ENOENT') throw e; } };   // undefined where the log isn't in this checkout
const V = NAME === 'dma' ? require('./dma/variants.js') : null; const tally = {}; let bad = 0; const say = (k, s, w) => { (tally[k] ??= {})[s] = (tally[k][s] || 0) + 1; if (s === 'WRONG' || s === 'MISSING') bad++; if (ALL || s === 'WRONG' || s === 'MISSING' || s === 'NOTE') console.log(s.padEnd(8) + w); };
// statistics of its own, so that a fault in engine.js cannot confirm itself
const med = (v) => { const a = v.slice().sort((x, y) => x - y), h = a.length >> 1; return a.length % 2 ? a[h] : (a[h - 1] + a[h]) / 2; };
function stat(v, a) {
  let lo = Infinity, hi = -Infinity, sum = 0; for (const x of v) { if (x < lo) lo = x; if (x > hi) hi = x; sum += x; } const mean = sum / v.length; let m;
  if (a === 'min') return lo; if (a === 'max') return hi; if (a === 'sum') return sum; if (a === 'mean') return mean; if (a === 'median') return med(v); if (a === 'count') return v.length;
  if (a === 'sd') { let q = 0; for (const x of v) q += (x - mean) * (x - mean); return Math.sqrt(q / (v.length - 1)); }
  if ((m = /^(count|pct)(<=|>=|<|>|=)(-?[\d.]+)$/.exec(a))) { const t = Number(m[3]); let n = 0; for (const x of v) if (m[2] === '<' ? x < t : m[2] === '>' ? x > t : m[2] === '=' ? x === t : m[2] === '<=' ? x <= t : x >= t) n++; return m[1] === 'pct' ? 100 * n / v.length : n; }
  if ((m = /^q(\d+)$/.exec(a))) { const b = v.slice().sort((x, y) => x - y); return b[Math.min(b.length - 1, Math.floor(b.length * m[1] / 100))]; }
  return null;
}
// a reader of its own for recipes that are a regular expression; the calc.js readers are the ones the page was made with
function read(r) {
  if (r.calc) return E.samples(r).map((s) => ({ v: s.v, unit: s.unit, p: s.p, x: s.x }));
  const out = [], G = [].concat(r.g ?? 1);
  for (const p of E.logs(r.test, r)) { let on = !r.sec; for (const L of E.text(p).split('\n')) {
    if (r.sec && (r.hdr ? new RegExp(r.hdr).test(L) : /^\S/.test(L))) { on = new RegExp(r.sec).test(L); if (!r.same) continue; } if (!on) continue;
    const q = new RegExp(r.re, 'g'); let m; while ((m = q.exec(L))) { for (const g of G) if (m[g] !== undefined) { const t = m[g].trim(), c = /^(\d+):(\d\d):(\d\d)$/.exec(t); out.push({ v: c ? (+c[1] * 60 + +c[2]) * 75 + +c[3] : Number(t), unit: E.unitOf(p), p }); } if (!r.all || m[0] === '') break; } } }
  return r.keep ? out.filter((s) => (r.keep[0] == null || s.v >= r.keep[0]) && (r.keep[1] == null || s.v <= r.keep[1])) : out;
}
// finding 32's grid, by trying 20,000 phases of one turn at LBA 0 instead of a vector sum: the best mean cosine ('gridr') and the share within a quarter turn of that phase ('gridpct')
const grid = (v, what) => { const T = Math.sqrt(89.73) * 451584; let best = -2, at = 0; for (let k = 0; k < 20000; k++) { const p = k * T / 20000; let c = 0; for (const x of v) c += Math.cos(2 * Math.PI * (x - p) / T); if (c > best) { best = c; at = p; } } return what === 'gridr' ? best / v.length : 100 * v.filter((x) => { const d = (((x - at) % T) + T) % T; return Math.min(d, T - d) < T / 4; }).length / v.length; };
const ORDER = ['1000', '1001', '1001 #2', '5000', '5501', '5501 #2', '5501 #3', '7001', '7501', '7501 #2', '7502', '9001', '9001 #2', '101'];
const memo = {}; const samples = (r) => { const { agg, per, over, div, add, dig, ...k } = r; return (memo[JSON.stringify(k)] ??= read(r)); };
function value(r) {
  const s = samples(r); if (!s.length) return r.zero ? 0 : NaN; let v;
  if (r.agg === 'runs') v = new Set(s.map((x) => x.p)).size; else if (r.agg === 'units') v = new Set(s.map((x) => x.unit)).size; else if (/^grid/.test(r.agg)) v = grid(s.map((x) => x.v), r.agg); else if (/^fit/.test(r.agg)) v = E.compute({ ...r, div: 1, add: 0 }).v;
  else if (r.agg === 'step') { const g = {}; for (const x of s) (g[x.p] ??= []).push(x.v); const L = Object.values(g), n = Math.min(...L.map((a) => a.length)); v = 0; for (let i = 0; i < n; i++) { const c = L.map((a) => a[i]); v += (Math.max(...c) - Math.min(...c)) / n; } }
  else if (r.per) { const g = {}; for (const x of s) (g[r.per === 'unit' ? x.unit : x.p] ??= []).push(x.v); v = stat(Object.values(g).map((a) => stat(a, r.agg)), r.over); } else v = stat(s.map((x) => x.v), r.agg);
  return v / (r.div || 1) + (r.add || 0);
}
const num = (s) => Number(String(s).replace(/,/g, '').replace(/[Mk%]$/, (c) => (c === 'M' ? 'e6' : c === 'k' ? 'e3' : '')));
const spxFile = [path.join(E.ROOT, 'psx-spx.txt')].find((p) => fs.existsSync(p)), spx = spxFile && fs.readFileSync(spxFile, 'latin1').toLowerCase();
const src = {}; const source = (t) => (src[t] ??= (() => { const d = path.join(E.ROOT, 'hwtests', t); return fs.existsSync(d) ? fs.readdirSync(d).filter((f) => /\.(cpp|c|h|s|md)$/.test(f)).map((f) => fs.readFileSync(path.join(d, f), 'latin1')).join('\n') : ''; })());
const inTest = (t, tests) => { const n = String(num(t)); if (n === 'NaN') return true; const re = new RegExp('(?<![\\d.])(?:' + [t, n, String(t).replace(/[Mk%]$/, '')].map((x) => x.replace(/[.+]/g, '\\$&')).join('|') + ')(?![\\d])'); return tests.some((q) => re.test(source(q)) || E.logs(q).slice(0, 3).some((p) => re.test(E.text(p)))); };
{ const known = new Set(Object.values(J.logsets).flat()), fresh = new Set(); for (const f of J.findings) for (const t of f.tests) for (const p of [...E.logs(t), ...E.logs(t, { units: ['5501 #3'] })]) if (!known.has(p)) fresh.add(p); E.only(known); for (const p of fresh) say('log', 'NEW', p); }
for (const id of Object.keys(J.logsets)) for (const p of J.logsets[id]) if (!fs.existsSync(path.join(E.ROOT, 'consoles', p))) say('log', 'MISSING', id + ' ' + p); else say('log', 'OK', p);
for (const f of J.findings) {
  for (const t of f.tests) say('test', fs.existsSync(path.join(E.ROOT, 'hwtests', t)) || (NAME === 'cd' ? !/^cd-/.test(t) : NAME === 'cpu' ? /^cpu_/.test(t) /* ps1-tests' own */ || fs.existsSync(path.join(E.ROOT, 'generated', t + '.exe')) : NAME === 'dma' ? /^dma_/.test(t) : NAME === 'time' ? /^timers_|^runner-(toggle|x2sweep)$/.test(t) : NAME === 'gte' ? /^gte_/.test(t) || ['', 'program-only'].some((d) => fs.existsSync(path.join(E.ROOT, 'generated', d, t + '.exe'))) : NAME === 'system' ? /^(memctrl|fields|cartcap|frames-decoded)$/.test(t) /* records made around a test */ || t === 'rerun-1402-2' /* a run of fuzz-all */ : t === 'runner-lock') || fs.existsSync(path.join(E.ROOT, 'hwtests', t.replace(/(-r\d)?-[0-9a-f]{8}$/, ''))) ? 'OK' : 'MISSING', f.id + ' the test ' + t);
  const ev = new Set();
  { const used = new Set(), left = new Set(); for (const n of f.numbers) if (n.logs && n.kind !== 'runs') for (const p of J.logsets[n.logs]) used.add(p); for (const o of f.omitted || []) { const L = J.logsets[o.logs]; if (L.length !== o.count || !o.reason) say('omitted', 'WRONG', f.id + ' ' + JSON.stringify(o.of)); for (const p of L) { left.add(p); if (used.has(p)) say('omitted', 'WRONG', f.id + ': used and left out: ' + p); } }
    for (const t of f.tests) for (const p of [...E.logs(t), ...E.logs(t, { units: ['5501 #3'] })]) say('omitted', used.has(p) || left.has(p) ? 'OK' : 'WRONG', 'finding ' + f.id + ': ' + p + ' is neither used nor listed as left out'); }
  for (const n of f.numbers) {
    const w = 'finding ' + f.id + ': '; const k = n.kind;
    if (k === 'measured' || k === 'rounded') {
      const v = value(n.recipe), desc = n.recipe.test + ' ' + (n.recipe.calc ? n.recipe.calc + ' ' + JSON.stringify(n.recipe.a) : '/' + n.recipe.re + '/') + ' ' + (n.recipe.per ? n.recipe.over + ' over ' + n.recipe.per + 's of ' : '') + n.recipe.agg;
      if (Number.isNaN(v)) { say(k, 'MISSING', w + n.shown + ' - nothing found for ' + desc); continue; }
      const shows = n.recipe.hex ? Math.round(v).toString(16).toUpperCase().padStart(2, '0') + 'h' : E.show(v, n.recipe), ok = k === 'measured' ? shows === n.shown : Math.abs(Math.abs(v) - num(n.shown)) <= num(n.shown) * parseFloat(n.tolerance) / 100;
      say(k, ok ? 'OK' : 'WRONG', w + n.shown + (ok ? '' : ' but the logs give ' + v) + ' - ' + desc);
      if (typeof n.value === 'number') { const same = Math.abs(v - n.value) <= 1e-6 * Math.max(1, Math.abs(v)); say('value', same ? 'OK' : 'WRONG', w + n.shown + ': its value is ' + n.value + ', the logs give ' + v); }
      if (n.line) { const T = lineOf(n.line); const same = T !== undefined && T.trim().slice(0, 160) === n.line.text; say('line', T === undefined ? 'MISSING' : same ? 'OK' : 'WRONG', w + n.shown + ' line ' + n.line.n + ' of ' + n.line.log);
        if (same && !n.recipe.calc) { const m = [...T.matchAll(new RegExp(n.recipe.re, 'g'))].some((q) => [].concat(n.recipe.g ?? 1).some((g) => q[g] !== undefined && Math.abs(num(q[g]) / (n.recipe.div || 1) + (n.recipe.add || 0) - n.value) < 1e-5 * Math.max(1, Math.abs(n.value)))); if (!/:\d\d:/.test(n.line.text.slice(0, 0)) && !m) say('line', 'WRONG', w + n.shown + ' is not in its quoted line'); } }
    } else if (k === 'runs') {
      const L = E.logs(n.of.test, n.of), by = {}; for (const p of L) { const u = E.unitOf(p); by[u] = (by[u] || 0) + 1; ev.add(p); }
      const ok = L.length === n.total && Object.keys(n.shown).length === Object.keys(by).length && Object.entries(n.shown).every(([u, c]) => by[u] === c); say(k, ok ? 'OK' : 'WRONG', w + 'runs of ' + n.of.test + ' ' + JSON.stringify(n.shown) + (ok ? '' : ' but there are ' + JSON.stringify(by)));
      const s = n.said || n.of.test + ' (' + Object.entries(n.shown).sort((a, b) => ORDER.indexOf(a[0]) - ORDER.indexOf(b[0])).map(([u, c]) => u + ' ×' + c).join(', ') + ')'; if (!page.includes(s)) say(k, 'WRONG', w + 'the page does not say ' + s);
    } else if (k === 'quote') {
      const L = E.logs(n.of.test, n.of), re = new RegExp(n.match), hit = L.filter((p) => E.text(p).split('\n').some((x) => re.test(x))); const ok = hit.length === n.in_logs && L.length === n.of_logs && re.test(lineOf(n.line) || ''); say(k, ok ? 'OK' : hit.length ? 'WRONG' : 'MISSING', w + n.of.test + ' /' + n.match + '/ in ' + n.in_logs + ' of ' + n.of_logs + (ok ? '' : ', now ' + hit.length + ' of ' + L.length));
    } else if (k === 'calc') { if (!/^[\d.\s+*/(),-]*(?:(?:round|sqrt)[\d.\s+*/(),-]*)*$/.test(n.of)) { say(k, 'WRONG', w + 'not arithmetic: ' + n.of); continue; }
      const round = (x, d = 0) => { const q = 10 ** d; return Math.round(x * q) / q; }, v = Function('round', 'sqrt', 'return ' + n.of)(round, Math.sqrt), ok = Math.abs(v - num(n.shown)) < 1e-9; say(k, ok ? 'OK' : 'WRONG', w + n.shown + ' = ' + n.of + (ok ? '' : ' = ' + v));
    } else if (k === 'spx') { const h = n.of.replace(/h$/, ''), ok = parseInt(h, 16) === num(n.shown); say(k, ok ? 'OK' : 'WRONG', w + n.shown + ' = ' + n.of); if (spx) say(k, spx.includes(n.of.toLowerCase()) ? 'OK' : 'MISSING', w + n.of + ' in psx-spx');
    } else if (k === 'setting') { const t = f.tests.length ? f.tests : []; if (!t.length || inTest(n.shown, t)) say(k, 'OK', w + n.shown); else say(k, 'NOTE', w + n.shown + ' is typed by hand and not in the source or the first logs of ' + t.join(', '));
    } else if (k === 'stored' && V) { const why = V.stale() || (V.sha() !== n.sha1 ? n.file + ' is not the file the page was made with' : null), v = why ? null : V.get(n.of);
      say(k, !why && v === num(n.shown) ? 'OK' : 'WRONG', w + n.shown + ' ' + n.of + (why ? ': ' + why : v === num(n.shown) ? '' : ' but the file has ' + v));
    } else if (k !== 'sure') say(k, 'LISTED', w + n.shown);
  }
  for (const c of f.by_console || []) { const m = c.console.slice(5), L = [...ev].filter((p) => E.unitOf(p).split(' ')[0] === m), u = new Set(L.map(E.unitOf)).size, w = 'finding ' + f.id + ', ' + c.console + ': ';
    say('by console', c.units === u && c.logs === L.length && c.measured === L.length > 0 && (c.agrees === null) === !L.length ? 'OK' : 'WRONG', w + c.units + ' units, ' + c.logs + ' logs, counted ' + u + ' and ' + L.length);
    for (const o of c.own || []) for (const n of o.numbers) { const v = value(n.recipe), s = E.show(v, n.recipe); if (typeof n.value === 'number') { const same = Math.abs(v - n.value) <= 1e-6 * Math.max(1, Math.abs(v)); say('value', same ? 'OK' : 'WRONG', w + n.shown + ': its value is ' + n.value + ', the logs give ' + v); }
      say('by console', s === n.shown && o.says.includes(n.shown) && n.recipe.units.length === 1 && 'SCPH-' + n.recipe.units[0] === o.unit ? 'OK' : 'WRONG', w + n.shown + (s === n.shown ? '' : ' but the logs give ' + v) + ' - ' + o.says); } }
  if (NAME === 'dma' || NAME === 'gte') for (const o of f.omitted || []) for (const p of J.logsets[o.logs]) if (ev.has(p)) say('omitted', 'WRONG', 'finding ' + f.id + ': counted in the evidence and left out: ' + p);
  for (const n of f.numbers) if (n.kind === 'sure') { const u = new Set([...ev].map(E.unitOf)).size, ok = u === n.shown.units && ev.size === n.shown.runs; say('sure', ok ? 'OK' : 'WRONG', 'finding ' + f.id + ': ' + n.shown.units + ' units, ' + n.shown.runs + ' logs' + (ok ? '' : ', counted ' + u + ' and ' + ev.size)); }
}
if (J.plain_fields) { const at = {}; for (const f of J.findings) at[f.id] = f; for (const f of J.findings) { if (!/^[DMY]?\d+$/.test(f.id)) continue; const may = new Set([f, ...(f.also || []).map((x) => at[x])].flatMap((x) => x.models)), seen = new Set(), bad = []; for (const g of f.differs || []) for (const u of g.units) { if (u !== 'rest' && !may.has(u)) bad.push(u + ' has no log in it'); if (seen.has(u)) bad.push(u + ' is in two groups'); seen.add(u); } say('plain line', !f.plain ? 'MISSING' : bad.length ? 'WRONG' : 'OK', 'finding ' + f.id + ' ' + bad.join(', ')); } }
const L = lint(page, J.findings, NAME); for (const x of L) say('page numeral', 'WRONG', x + ' is not in the finding\'s numbers'); if (!L.length) say('page numeral', 'OK', 'all');
console.log('\n' + NAME + '.json against ' + (process.env.PS1_CONSOLE_TESTS ? 'the given checkout' : 'this checkout') + ':');
for (const k of Object.keys(tally)) console.log('  ' + k.padEnd(16) + Object.entries(tally[k]).map(([s, n]) => s + ' ' + n).join('   '));
console.log(bad ? bad + ' WRONG or MISSING' : 'everything OK'); process.exitCode = bad ? 1 : 0;
