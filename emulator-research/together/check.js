// Checks together.md and together.json against the nine other chapters. Needs only Node.js. Run: node together/check.js   (in the folder that holds the chapters)
//   1. every finding or section named in a citation exists in that chapter, under that number, and the link's target is its heading
//   2. every number stands in the text of a finding cited for it: in the same table row, or by the next citation of the same paragraph
//   3. every sum is worked out again from together.json, and its terms stand in the cited findings or are given numbers of the example
//   4. every link has its target; every test named exists in hwtests/ or generated/ (when the script lies in a checkout)
//   What it misses: a wrong small number that stands in the cited finding for another reason. --look prints each piece of text with the places where its numbers stand, to be read by eye
'use strict';
const fs = require('fs'), path = require('path'), HERE = __dirname, UP = path.join(HERE, '..');
const PUB = fs.existsSync(path.join(UP, 'public', 'cd.md')) ? path.join(UP, 'public') : UP, LOOK = process.argv.includes('--look');
const rd = (f) => fs.readFileSync(f, 'utf8').replace(/\r\n/g, '\n');
const NAME = { CD: 'cd', GPU: 'gpu', SPU: 'spu', CPU: 'cpu', Ports: 'io', DMA: 'dma', Timing: 'time', GTE: 'gte', System: 'system' }, SEC = { rules: 'What an emulator should do', conventions: 'Conventions', Open: 'Open', stories: 'What cost us the most time' };
const slug = (h) => h.trim().toLowerCase().replace(/<[^>]+>/g, '').replace(/[^\p{L}\p{M}\p{Nd}\p{Pc}\- ]/gu, '').replace(/ /g, '-');
function parts(md) {   // anchor -> { head, text }: the text under a heading, down to the next one of its depth or higher
  const seen = {}, out = {}; let code = false, open = [];
  for (const l of md.split('\n')) {
    if (/^```/.test(l)) code = !code; const m = !code && /^(#{1,6}) (.*)$/.exec(l);
    if (m) { const s = slug(m[2].replace(/[*`]/g, '').replace(/\[([^\]]*)\]\([^)]*\)/g, '$1')), a = seen[s] ? s + '-' + seen[s] : s; seen[s] = (seen[s] || 0) + 1; open = open.filter((o) => o.depth < m[1].length); open.push(out[a] = { depth: m[1].length, head: m[2], lines: [] }); }
    open.forEach((o) => o.lines.push(l));
  }
  for (const o of Object.values(out)) o.text = o.lines.join('\n'); return out;
}
const CH = {}; for (const c of Object.values(NAME)) CH[c] = parts(rd(path.join(PUB, c + '.md')));
const page = rd(path.join(UP, 'together.md')), js = JSON.parse(rd(path.join(UP, 'together.json'))), own = parts(page), bad = [];
let cites = 0, numbers = 0, sums = 0, links = 0, tests = 0;
/* 1 and 4: links */
const LINK = /\[([^\]]+)\]\(([^)\s]+)\)/g, places = new Set();
for (const m of page.matchAll(LINK)) {
  links++; const [f, a] = m[2].split('#'); if (!f) { if (!own[a]) bad.push('no heading here: ' + m[0]); else if (/^T\d+$/.test(m[1]) && !own[a].head.startsWith(m[1] + '. ')) bad.push('wrong heading: ' + m[0]); continue; }
  const c = f.replace(/\.md$/, ''); if (!CH[c]) { bad.push('no chapter: ' + m[0]); continue; } if (a === undefined) continue;
  const p = CH[c][a]; if (!p) { bad.push('no such place: ' + m[0]); continue; }
  const t = /^(\w+) (\w+)$/.exec(m[1]); if (!t || NAME[t[1]] !== c) { bad.push('name and file differ: ' + m[0]); continue; }
  cites++; places.add(c + ' ' + t[2]); if (SEC[t[2]] ? p.head !== SEC[t[2]] : !p.head.startsWith(t[2] + '. ')) bad.push('another finding stands there: ' + m[0] + ' -> ' + p.head);
}
for (const f of js.findings) { const h = Object.values(own).find((o) => o.head === f.id + '. ' + f.title); if (!h) bad.push('json: no heading for ' + f.id); for (const r of f.from) { const p = CH[r.chapter][r.anchor]; if (!p) bad.push(`json: ${f.id} -> ${r.chapter}#${r.anchor}`); else if (!SECN(r.id) && !p.head.startsWith(r.id + '. ')) bad.push(`json: ${f.id} -> ${r.chapter} ${r.id}`); else if (h && !h.text.includes(`${r.chapter}.md#${r.anchor})`)) bad.push(`json: ${f.id} names ${r.chapter} ${r.id}, the page doesn't`); } }
function SECN(x) { return Object.values(SEC).includes(x); }
/* 2: numbers */
const NUM = /(?<![\w.,])\d[\d,]*(?:\.\d+)?(?![\w]|[.,]\d)/g, HEX = /(?<![\w])[0-9A-F]*[0-9][0-9A-F]*h\b|(?<![\w])[0-9A-F]{2,8}h\b/g, SIZE = /(?<![\w.,])\d+x\d+\b/g;
const names = (s) => s.replace(/`[^`]*`/g, ' ').replace(/\bSCPH-\d+(?:(?:,| and| or) (?:1001|5000|5501|7001|7501|7502|9001|101)\b)*/g, ' ').replace(/\b(?:DMA|IRQ|INT|MFC|CFC|LWC|SWC|AVSZ|COM|Y|T)\d\b/g, ' ').replace(/\bTimers? \d(?:(?:,| and) \d)*/g, ' ').replace(/\b(?:mode|KSEG|index) ?\d\b/g, ' ').replace(/\bpsx-spx\b/g, ' ').replace(/no\$psx [\d.]+/g, ' ');
const flat = (s) => s.replace(/(\d)\s+(?=\d{3}\b)/g, '$1 ');
const has = (text, n) => new RegExp('(?<![\\d.,])' + n.replace(/[.]/g, '\\.') + '(?![\\d]|[.,]\\d)').test(text) || (/^\d+$/.test(n) && +n >= 1000 && has2(text, (+n).toLocaleString('en-US')));
const has2 = (t, n) => new RegExp('(?<![\\d.,])' + n + '(?![\\d]|[.,]\\d)').test(t);
const cited = (s) => [...s.matchAll(LINK)].filter((m) => m[2].includes('.md#')).map((m) => { const [f, a] = m[2].split('#'); return { name: m[1], text: (CH[f.replace(/\.md$/, '')][a] || { text: '' }).text }; });
const entry = {}; for (const f of js.findings) entry[f.id] = f; for (const [k, f] of Object.entries(js.sections)) entry[k] = f;
let at = 'intro', steps = false, header = null;
const used = {};
function piece(s, C, where) {   // a piece of text with the findings cited for it
  const e = entry[at] || { sums: [], given: [] }, free = new Set([...e.sums.map((x) => x.shown), ...e.given]); const t = names(s.replace(LINK, ' '));
  const N = [...new Set([...t.matchAll(SIZE)].map((m) => m[0]))], rest = t.replace(SIZE, ' '), H = [...new Set([...rest.matchAll(HEX)].map((m) => m[0]))], M = [...new Set([...rest.replace(HEX, ' ').matchAll(NUM)].map((m) => m[0].replace(/,$/, '')))];
  const miss = [], seen = [];
  for (const n of [...N, ...H, ...M]) { numbers++; if (free.has(n)) { seen.push([n, 'our own']); continue; } const hit = C.filter((c) => /h$/.test(n) || /x/.test(n) ? c.text.includes(n) : has(c.text, n)); if (hit.length) seen.push([n, hit]); else miss.push(n); }
  if (miss.length) bad.push(`${at}: ${miss.join(' | ')} not in ${C.map((c) => c.name).join(', ') || 'anything: no citation'}: "${s.replace(LINK, '$1').trim().slice(0, 110)}"`);
  if (LOOK) { console.log(`\n[${at}] ${s.replace(LINK, '$1').trim()}`); for (const c of C) { const h = CH_head(c); console.log('   = ' + c.name + ': ' + h); } for (const [n, h] of seen) if (h !== 'our own') { const c = h[0], i = c.text.search(new RegExp('(?<![\\d.,])' + n.replace(/[.()]/g, '\\$&'))); console.log(`   ${n} <- ${c.name}: ...${c.text.slice(Math.max(0, i - 90), i + n.length + 70).replace(/\n/g, ' / ')}...`); } }
}
function CH_head(c) { const b = /\*\*([\s\S]+?)\*\*/.exec(c.text); return c.text.length > 9000 && !b ? '(section)' : ((b || [])[1] || '').slice(0, 260); }
for (const l of page.split('\n')) {
  const h = /^(#{1,3}) (?:(T\d+)\. )?(.*)$/.exec(l); if (h) { at = h[1] === '#' ? 'intro' : h[2] || '"' + h[3] + '"'; header = null; continue; }
  if (!l.trim() || /^\|[-: |]+\|$/.test(l) || at === '"Contents"') { if (!l.trim()) header = null; continue; }
  if (/^\|/.test(l)) { if (header === null) { header = cited(l); steps = /^\| Step \|/.test(l); piece(l, header); continue; } piece(steps ? l.replace(/^\| \d+ \|/, '|') : l, [...cited(l), ...header]); continue; }   // a first column headed Step counts the rows
  let rest = l.replace(/^\s*(?:- |\d+\. )/, ''); const CIT = /\((?:\[[^\]]+\]\([^)\s]+\)(?:, )?)+\)/g; let k = 0, m;
  while ((m = CIT.exec(rest))) { const C = cited(m[0]); if (!C.length) continue; piece(rest.slice(k, m.index), C); k = m.index + m[0].length; }
  const tail = rest.slice(k); if (tail.trim()) { const lead = /^\*\*/.test(l) && k === 0 ? cited(own[Object.keys(own).find((a) => own[a].head.startsWith(at + '. '))]?.text || '') : []; piece(tail, lead); }
}
/* 3: sums */
for (const [id, e] of Object.entries(entry)) for (const s of e.sums) {
  sums++; if (!/^[\d.()*\/+\- ]+$/.test(s.sum)) { bad.push(id + ': no plain sum: ' + s.sum); continue; } const v = Function('return ' + s.sum)(), want = +s.shown.replace(/,/g, ''), dec = (s.shown.split('.')[1] || '').length;
  if (+v.toFixed(dec) !== want) bad.push(`${id}: ${s.sum} = ${v}, the page has ${s.shown}`);
  const T = e.from.map((r) => CH[r.chapter][r.anchor].text), giv = new Set([...s.given, ...e.given].map((x) => x.replace(/,/g, '')));
  for (const n of s.sum.match(/\d+(?:\.\d+)?/g)) if (n !== '100' && !giv.has(n) && !T.some((t) => has(t, n) || has2(t, (+n).toLocaleString('en-US', { maximumFractionDigits: 6 })))) bad.push(`${id}: the sum's ${n} stands in no cited finding`);
}
/* 4: tests */
const HW = ['../../hwtests', '../hwtests'].map((d) => path.join(HERE, d)).find((d) => fs.existsSync(path.join(d, 'build'))) || (process.argv.find((a) => a.startsWith('--hwtests=')) || '').slice(10);
const T = new Set([...page.matchAll(/`([a-z0-9]+(?:[-_][a-z0-9]+)+)`/g)].map((m) => m[1])); for (const l of page.split('\n')) if (/^\| \d+ \|/.test(l)) for (const m of l.split(' | ')[2].matchAll(/`([^`]+)`/g)) T.add(m[1]);   // and every name in the Tests column
const GEN = HW && path.join(HW, '..', 'generated'); if (HW) for (const t of T) { tests++; if (![path.join(HW, t), path.join(HW, 'build', t + '.exe'), path.join(GEN, t + '.exe'), path.join(GEN, 'program-only', t + '.exe')].some((p) => fs.existsSync(p))) bad.push('no test ' + t); }
for (const b of bad) console.log('BAD  ' + b);
console.log(`${links} links, ${cites} citations of ${places.size} places in ${new Set([...places].map((p) => p.split(' ')[0])).size} chapters, ${numbers} numbers, ${sums} sums, ${HW ? tests : 'no'} tests looked up, ${page.split(/\s+/).length} words: ${bad.length ? bad.length + ' FAULTS' : 'all right'}`);
process.exitCode = bad.length ? 1 : 0;
