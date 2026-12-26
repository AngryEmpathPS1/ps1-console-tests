// together/together.src.md -> ../together.md and ../together.json (or, with a folder as argument, into that folder).
//   {cpu 22; time 3}   a citation: a link to finding 22 of cpu.md and to finding 3 of time.md. {cpu Open} links to a section
//   {=2*3|6|a,b}       a number of our own: printed as 6; a and b are the given numbers of an example, everything else in the sum must stand in a cited finding
//   {!1,000}           a given number of an example
//   {T 4}              a link to T4 of this page; {:T 4} and {:cpu 22} the same without the brackets
//   {contents}         the list of contents
// The chapters are read from ../public (the folder the page is made for) or, once it lies there, from ..
'use strict';
const fs = require('fs'), path = require('path');
const HERE = __dirname, UP = path.join(HERE, '..'), PUB = fs.existsSync(path.join(UP, 'public', 'cd.md')) ? path.join(UP, 'public') : UP;
const rd = (f) => fs.readFileSync(f, 'utf8').replace(/\r\n/g, '\n');
const NAME = { cd: 'CD', gpu: 'GPU', spu: 'SPU', cpu: 'CPU', io: 'Ports', dma: 'DMA', time: 'Timing', gte: 'GTE', system: 'System' };
const slug = (h) => h.trim().toLowerCase().replace(/<[^>]+>/g, '').replace(/[^\p{L}\p{M}\p{Nd}\p{Pc}\- ]/gu, '').replace(/ /g, '-');   // GitHub's rule for a heading's anchor
function headings(md) { const seen = {}, out = []; let code = false; for (const l of md.split('\n')) { if (/^```/.test(l)) code = !code; const m = !code && /^(#{1,6}) (.*)$/.exec(l); if (!m) continue; const s = slug(m[2].replace(/[*`]/g, '').replace(/\[([^\]]*)\]\([^)]*\)/g, '$1')); out.push({ depth: m[1].length, text: m[2], anchor: seen[s] ? s + '-' + seen[s] : s }); seen[s] = (seen[s] || 0) + 1; } return out; }
const CH = {};
for (const c of Object.keys(NAME)) {
  const md = rd(path.join(PUB, c + '.md')), hs = headings(md), ls = md.split('\n'), F = {}; let k = -1, cur = [], code = false;
  for (const l of ls) { if (/^```/.test(l)) code = !code; if (!code && /^#{1,6} /.test(l)) { k++; const h = hs[k], id = (h.depth === 3 && /^([A-Z]?\d+)\. /.exec(h.text) || [])[1]; const name = id && !F[id] && !/^A\d/.test(id) ? id : h.depth === 2 ? h.text : null; if (h.depth === 2) cur = []; if (name) { F[name] = { anchor: h.anchor, title: h.text.replace(/^[A-Z]?\d+\. /, ''), lines: [] }; cur = h.depth === 3 ? [cur[0], F[name]].filter(Boolean) : [F[name]]; } else if (h.depth <= 3) cur = cur.slice(0, 1); } cur.forEach((f) => f.lines.push(l)); }
  for (const f of Object.values(F)) f.text = f.lines.join('\n');
  CH[c] = F;
}
const SEC = { rules: 'What an emulator should do', conventions: 'Conventions', Open: 'Open', cost: 'What cost us the most time' };
function look(c, id) { const F = CH[c], f = F && (F[id] || F[SEC[id]]); if (!f) throw new Error('no ' + c + ' ' + id); return f; }
module.exports = { CH, look, slug, headings, NAME, SEC, PUB };
if (require.main === module) {
  const OUT = process.argv[2] ? path.resolve(process.argv[2]) : UP;
  let src = rd(path.join(HERE, 'together.src.md')); const own = headings(src.replace(/\{contents\}/, '')), T = {}; for (const h of own) { const m = /^(T\d+)\. /.exec(h.text); if (m) T[m[1]] = h; }
  const record = {}; let at = 'intro'; const R = () => (record[at] = record[at] || { from: [], sums: [], given: [] });
  const cite = (s) => { const L = s.split(/;\s*/).map((x) => { const m = /^(\w+) (\w+)$/.exec(x.trim()); if (!m) throw new Error('bad citation ' + x); const [, c, id] = m; if (c === 'T') { const h = T['T' + id]; if (!h) throw new Error('no T' + id); return `[T${id}](#${h.anchor})`; } const f = look(c, id), key = SEC[id] || id; if (!R().from.some((y) => y.chapter === c && y.id === key)) R().from.push({ chapter: c, id: key, anchor: f.anchor }); return `[${NAME[c]} ${SEC[id] ? (id === 'cost' ? 'stories' : id === 'Open' ? 'Open' : id) : id}](${c}.md#${f.anchor})`; }); return '(' + L.join(', ') + ')'; };
  const out = src.split('\n').map((l) => {
    const h = /^(#{2,3}) (?:(T\d+)\. )?(.*)$/.exec(l); if (h) at = h[2] || '"' + h[3] + '"';
    return l.replace(/\{=([^|{}]+)\|([^|{}]+)(?:\|([^{}]*))?\}/g, (m, e, v, g) => { R().sums.push({ shown: v, sum: e.trim(), given: g ? g.split(/;\s*/) : [] }); return v; }).replace(/\{!([^{}]+)\}/g, (m, v) => { R().given.push(v); return v; })
      .replace(/\{contents\}/, () => own.filter((x) => x.depth === 2 && x.text !== 'Contents' || x.depth === 3 && /^T\d+\. /.test(x.text)).map((x) => (x.depth === 2 ? `- [${x.text}](#${x.anchor})` : `  - [${x.text}](#${x.anchor})`)).join('\n'))
      .replace(/\{(:?)(\w+ \w+(?:;\s*\w+ \w+)*)\}/g, (m, b, s) => (b ? cite(s).slice(1, -1) : cite(s)));
  });
  const left = out.join('\n').match(/\{[^}]*\}/g); if (left) throw new Error('left over: ' + left.join(' '));
  const md = out.join('\n'); fs.writeFileSync(path.join(OUT, 'together.md'), md);
  const fnd = []; { const ls = md.split('\n'); let f = null; for (const l of ls) { const h = /^(#{2,3}) (?:(T\d+)\. )?(.*)$/.exec(l); if (h) { f = null; if (h[2]) fnd.push(f = { id: h[2], title: h[3], lines: [] }); } else if (f) f.lines.push(l); } }
  const plainLink = (s) => s.replace(/ ?\((?:\[[^\]]*\]\([^)]*\)(?:, )?)+\)/g, '').replace(/\[([^\]]*)\]\([^)]*\)/g, '$1');
  const known = new Set(fs.existsSync(path.join(HERE, 'tests.txt')) ? rd(path.join(HERE, 'tests.txt')).split('\n') : []);
  const findings = fnd.map((f) => { const t = f.lines.join('\n'), b = /\*\*([\s\S]+?)\*\*/.exec(t), r = record[f.id] || { from: [], sums: [], given: [] }; const claim = plainLink(b ? b[1] : ''); return { id: f.id, title: f.title, claim, plain: claim, models: [], runs: 0, confidence: 'put together from ' + r.from.length + ' places in the other chapters; nothing measured here', noticed_by: '', psx_spx: '', changed: '', date: '2026-12-25', tests: [...new Set([...t.matchAll(/`([a-z0-9]+(?:[-_][a-z0-9]+)*)`/g)].map((m) => m[1]).filter((x) => known.has(x)))], logs: '', from: r.from, sums: r.sums, given: r.given }; });
  const json = { chapter: 'together', date: '2026-12-25', source: 'the nine other chapters of this folder; no log is read for this page', how: 'node together/check.js: every citation exists, every number stands in a finding cited in the same sentence or table row, every sum is worked out again, every link has its target', plain_fields: 'plain', findings, sections: Object.fromEntries(Object.entries(record).filter(([k]) => !/^T\d/.test(k))) };
  const ser = '{\n' + Object.entries(json).map(([k, v]) => JSON.stringify(k) + ': ' + (Array.isArray(v) ? '[\n' + v.map((x) => JSON.stringify(x)).join(',\n') + '\n]' : JSON.stringify(v))).join(',\n') + '\n}\n'; JSON.parse(ser);
  fs.writeFileSync(path.join(OUT, 'together.json'), ser);
  console.log(`${findings.length} T entries, ${md.split(/\s+/).length} words, ${new Set(Object.values(record).flatMap((r) => r.from.map((f) => f.chapter + ' ' + f.id))).size} places cited`);
}
