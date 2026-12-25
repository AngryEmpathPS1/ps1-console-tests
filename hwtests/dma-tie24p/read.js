// hwtests/dma-tie24p/read.js <log> ... : each P group's values over all logs, armed first and al (range when they differ), and who starts first: 2 / 4 by E (one block each) or by the first block (f) where there are more.
const fs = require('fs'), G = {}, A = {}; let agree = 0, all = 0; const by = {};
for (const f of process.argv.slice(2)) for (const l of fs.readFileSync(f, 'latin1').split(/\r?\n/)) {
  const m = /^([AP]) (.*) :(.*)/.exec(l); if (!m) continue; const k = m[2].split(' '), v = m[3].trim().split(' ').map((x) => +x.replace(/^[a-z]/, ''));
  (by[m[1] + m[2]] = by[m[1] + m[2]] || []).push(m[3]);
  if (m[1] === 'A') { (A[`${k[0]} alone, ${k[2]} blocks`] = A[`${k[0]} alone, ${k[2]} blocks`] || []).push(v); continue; }
  const n2 = +k[3], n4 = +k[4]; (G[`${n2} ${n4} | prio ${k[1]} last ${k[2]}`] = G[`${n2} ${n4} | prio ${k[1]} last ${k[2]}`] || []).push({ v, armed: k[0], first: n2 > 1 ? (v[1] < v[2] ? 4 : 2) : n4 > 1 ? (v[0] < v[2] ? 2 : 4) : v[0] < v[1] ? 2 : 4 });
}
for (const v of Object.values(by)) { all++; if (new Set(v).size === 1) agree++; }
console.log('rows the same in every log:', agree, 'of', all);
const show = (vs) => vs[0].map((_, i) => { const x = vs.map((v) => v[i]), c = {}; x.forEach((y) => (c[y] = (c[y] || 0) + 1)); const lo = Math.min(...x), hi = Math.max(...x); return lo === hi ? lo : `${lo}-${hi}`; }).join('  ');
for (const k in A) console.log('A', k, ':', show(A[k]));
for (const k of Object.keys(G).sort()) { const c = {}; G[k].forEach((e) => (c[e.first] = (c[e.first] || 0) + 1)); console.log(k, ': first', JSON.stringify(c), ' ', show(G[k].map((e) => e.v))); }
