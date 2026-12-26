'use strict';
/*
 * tools/compare.js - is your log the same as ours? Puts a log of your console beside every log of the same test in consoles/.
 *
 *   node tools/compare.js mylogs/icache-iblksz1-runner.txt
 *   node tools/compare.js mylogs/icache-iblksz1-runner.txt --console=SCPH-7001     only our logs of that model
 *   node tools/compare.js mylogs/icache-iblksz1-runner.txt --all                   every line, not only the differing ones
 *
 * The test's name is the file's, without -runner.txt. Only logs taken under the runner are used (the ones named so). Each line of yours is one of these:
 *   same       one of our logs has this very line at this place
 *   in range   the words are the same, and every number lies between the smallest and the largest of ours
 *   other      neither. Not wrong: a console nobody has measured, or a test that needs a disc or an accessory you do not have, reads differently too
 * The exit code is 0 when no line is "other".
 */
require('./cli.js')(__filename);
const fs = require('fs'), path = require('path');
const args = process.argv.slice(2), file = args.find((a) => !a.startsWith('--')), only = (args.find((a) => a.startsWith('--console=')) || '').slice(10), all = args.includes('--all');
if (!file || !fs.existsSync(file)) { console.log('Which log? node tools/compare.js <folder>/<test>-runner.txt'); process.exit(2); }
const name = path.basename(file), ROOT = path.join(__dirname, '..', 'consoles');
if (!/-runner\.txt$/.test(name)) { console.log('The file must be called <test>-runner.txt, as hwrunner writes it.'); process.exit(2); }
const read = (f) => fs.readFileSync(f, 'latin1').replace(/\r\n?/g, '\n').replace(/\s+$/, '').split('\n');
const ours = []; (function walk(d) { for (const e of fs.readdirSync(d, { withFileTypes: true })) { const p = path.join(d, e.name); if (e.isDirectory()) walk(p); else if (e.name === name) ours.push(p); } })(ROOT);
const rel = (p) => path.relative(ROOT, p).split(path.sep).join('/'), use = ours.filter((p) => !only || rel(p).startsWith(only + '/')).map((p) => ({ p: rel(p), l: read(p) }));
if (!use.length) { console.log(`No log of ours is called ${name}${only ? ' on ' + only + (ours.length ? ` (${ours.length} on other models)` : '') : ''}.`); process.exit(2); }
const mine = read(file), models = new Map(); for (const u of use) { const m = u.p.split('/').slice(0, /^unit|^borrowed/.test(u.p.split('/')[1]) ? 2 : 1).join(' '); models.set(m, (models.get(m) || 0) + 1); }
console.log(`${name}: beside ${use.length} logs of ours (${[...models].map(([m, n]) => m + (n > 1 ? ' x' + n : '')).join(', ')})`);
/* a number: digits, or hexadecimal digits with at least one of 0-9 in front of or among them, standing alone */
const NUM = /(?<![A-Za-z0-9_])[+-]?(?:0x)?(?=[0-9a-fA-F]*\d)[0-9a-fA-F]+h?(?![A-Za-z0-9_])/g, shape = (l) => l.replace(NUM, '#').replace(/ +/g, ' '), nums = (l) => l.match(NUM) || [];
const value = (col) => { const hex = col.some((x) => /[a-fA-Fx]|h$/.test(x)) || col.some((x) => /^0\d/.test(x) && x.length >= 4); return (x) => { const t = x.replace(/^[+]/, '').replace(/h$/, ''); return hex ? (t[0] === '-' ? -parseInt(t.slice(1), 16) : parseInt(t, 16)) : +t; }; };
/* our line at the same place: the same line number, or the n-th line of the same shape where the logs have different lengths */
const place = (ls) => { const n = new Map(); return ls.map((l) => { const s = shape(l), k = n.get(s) || 0; n.set(s, k + 1); return s + '\n' + k; }); };
const where = use.map((u) => { const at = new Map(); place(u.l).forEach((k, i) => at.set(k, u.l[i])); return at; }), keys = place(mine), count = { same: 0, 'in range': 0, other: 0 };
mine.forEach((l, i) => {
  const at = use.map((u, k) => (u.l.length === mine.length ? u.l[i] : where[k].get(keys[i]))).filter((x) => x !== undefined); let r = 'other';
  if (at.includes(l)) r = 'same';
  else {
    const cand = at.filter((x) => shape(x) === shape(l)), a = nums(l);
    if (cand.length && a.every((x, c) => { const col = cand.map((y) => nums(y)[c]), v = value([...col, x]), all = col.map(v); return v(x) >= Math.min(...all) && v(x) <= Math.max(...all); })) r = 'in range';
  }
  count[r]++;
  if (r !== 'same' || all) { console.log(`${r.padEnd(9)} yours  ${l}`); if (r !== 'same') for (const x of [...new Set(at)].slice(0, 4)) console.log(`${''.padEnd(9)} ours   ${x}`); }
});
const twin = use.filter((u) => u.l.join('\n') === mine.join('\n')).map((u) => u.p);
console.log(`${mine.length} lines: ${count.same} same, ${count['in range']} in range, ${count.other} other`);
if (twin.length) console.log(`Your log is the same, letter for letter, as ${twin.length} of ours, for example consoles/${twin[0]}`);
process.exit(count.other ? 1 : 0);
