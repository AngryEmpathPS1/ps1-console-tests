'use strict';
// What goes wrong without each step of findings M44 and M45, counted on one SCPH-7001 log a test (its first). node variants.js writes variants.json (under a minute): the counts, and the hashes of the programs and logs they were counted from.
// check.js takes the numbers of the page from there. It refuses the file when its own hash isn't the one dma.json names, or when one of those programs or logs has changed since.
const fs = require('fs'), path = require('path'), crypto = require('crypto'), E = require('./engine.js');
const PROGRAMS = ['variants.js', 'mdec.js', 'color.js', 'decoded.js', 'fuzzmdec.js'], FILE = path.join(__dirname, 'variants.json');
// line ends don't count: a checkout on Windows may change them
const sha = (t) => crypto.createHash('sha1').update(t.replace(/\r/g, '')).digest('hex'), file = (f) => fs.readFileSync(path.join(__dirname, f), 'latin1');
// null if the stored file fits what lies here, else what doesn't
function stale() { if (!fs.existsSync(FILE)) return 'variants.json is missing'; const J = JSON.parse(file('variants.json')); for (const f of PROGRAMS) if (J.programs[f] !== sha(file(f))) return f + ' has changed since variants.json was made'; for (const p in J.logs) if (!fs.existsSync(path.join(E.ROOT, 'consoles', p)) || J.logs[p] !== sha(E.text(p))) return p + ' has changed since variants.json was made'; return null; }
module.exports = { stale, sha: () => sha(file('variants.json')), get: (k) => JSON.parse(file('variants.json')).counts[k] };
if (require.main === module) {
  const D = require('./decoded.js'), M = require('./mdec.js'), C = require('./color.js'), Z = require('./fuzzmdec.js'), counts = {}, logs = {};
  const log = (t) => { const p = E.logs(t, { units: ['7001'] })[0]; logs[p] = sha(E.text(p)); return E.text(p); };
  const count = (t, kind) => { let of = 0, wrong = 0; for (const c of D.cells(t, log(t))) if (kind ? kind.test(c.kind) : c.kind !== 'behind' && c.kind !== 'glitch') c.want.forEach((v, i) => { of++; wrong += c.got[i] !== v; }); return [wrong, of]; };
  const all = (name) => { for (const t of D.tests) { const [w, of] = count(t); counts[name + ' ' + t] = w; if (name === 'rule') counts['bytes ' + t] = of; } const s = Z.score(log('fuzz-mdec'), { M, C }); for (const k in s) counts[name + ' fuzz-mdec ' + k] = s[k][0]; };
  all('rule');
  for (const [name, k, v] of [['even', 'odd', 0], ['towards 0', 'floor', 0], ['no limit', 'clamp', 0], ['13 bits', 't2', 13], ['turned', 'order', 1], ['pass 1 uncut', 'w1', 0], ['pass 2 uncut', 'w2', 0], ['q 0 to -7FFh', 'q0max', 1], ['past 63', 'end63', 0], ['swallow', 'keep', 0]]) { const w = M.R[k]; M.R[k] = v; all(name); M.R[k] = w; }
  { const w = { ...M.R }; Object.assign(M.R, { w2: 0, sat9: 0 }); all('9 bits'); M.R.w1 = 0; all('9 bits, pass 1 uncut'); Object.assign(M.R, w); const k = '9 bits, pass 1 uncut fuzz-mdec '; counts['as at first fuzz-mdec all'] = counts[k + 'all'] - counts[k + 'signed 24'] - counts[k + 'signed 4']; } // the page's first text had no line for signed output at 24 and 4 bpp
  // the colour stage: rounded to 8 bits as at 24 bpp and then to 5; the green sum without its cleared bits, and with those of the Cr product cleared too
  const px = C.px, w17 = (v) => ((v + 0x10000) & 0x1ffff) - 0x10000, last = (s, d) => { s = Math.max(-32768, Math.min(32767, w17(s))) + 32768; return d === 24 ? Math.min(255, (s + 128) >> 8) : Math.min(31, (s + 1024) >> 11); };
  const green = { rule: (b, r) => ((-88 * b) & ~31) - 183 * r, none: (b, r) => -88 * b - 183 * r, both: (b, r) => ((-88 * b) & ~31) + ((-183 * r) & ~7) };
  const put = (name, t, f, kind) => { C.px = f; const [w, of] = count(t, kind); C.px = px; counts[name + ' ' + t] = w; counts[name + ' ' + t + ' of'] = of; };
  put('rounded twice', 'mdec-color', (y, b, r, d) => (d === 24 ? px(y, b, r, 24) : px(y, b, r, 24).map((v) => Math.min(31, (v + 4) >> 3))), /15$/);
  put('cut, then rounded', 'mdec-color', (y, b, r, d) => (d === 24 ? px(y, b, r, 24) : [359 * r, green.rule(b, r), 454 * b].map((t) => Math.min(31, (((Math.max(-32768, Math.min(32767, w17(256 * y + t))) + 32768) >> 8) + 4) >> 3))), /15$/);
  put('green uncut', 'mdec-color', (y, b, r, d) => [359 * r, green.none(b, r), 454 * b].map((t) => last(256 * y + t, d)), /^G/);
  let off = 0, pairs = 0; for (let b = -128; b < 128; b++) for (let r = -128; r < 128; r++) { pairs++; for (const y of [-20, 0, 33]) for (const d of [15, 24]) off += last(256 * y + green.rule(b, r), d) !== last(256 * y + green.both(b, r), d); } counts['Cr product cut too, pairs'] = pairs; counts['Cr product cut too, off'] = off;
  const J = { what: 'when one step of the rule is changed: "<change> <test>" = bytes wrong, "<change> fuzz-mdec <kind>" = pictures right; one SCPH-7001 log a test', programs: Object.fromEntries(PROGRAMS.map((f) => [f, sha(file(f))])), logs, counts };
  fs.writeFileSync(FILE, JSON.stringify(J, null, 1) + '\n'); for (const n of [...new Set(Object.keys(counts).map((k) => k.replace(/ mdec-.*/, '')))]) console.log(n.padEnd(20), Object.entries(counts).filter(([k, v]) => k.startsWith(n + ' mdec-') && v).map(([k, v]) => k.slice(n.length + 6) + ' ' + v).join('  '));
}
