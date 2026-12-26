'use strict';
// Reads of the slow regions (Expansion 1 and 2, BIOS ROM, SPU, CD) by their Delay/Size register and COM_DELAY: finding 59's rule, and the rows of exp1-read, exp1-read2 and slow-read it is checked on.
const f = (reg, com) => { const c = [0, 4, 8, 12].map((s) => (com >> s) & 15), b = (n) => (reg >> n) & 1; const d = b(11) ? Math.max((reg >> 4) & 15, c[3]) : (reg >> 4) & 15, own = b(8) ? Math.max(0, c[0] - 1) : 0, any = b(10) ? c[2] : 0; return { d, own, any, wide: b(12), step: d + 2 + own + any + (b(8) && b(10) && c[0] ? 1 : 0) }; };
const lone = (r, bytes) => r.d + 5 + (Math.max(1, bytes / (r.wide ? 2 : 1)) - 1) * r.step;
// what the next read waits: same region, or another; and 1 at least when it loads the same register as the one before
const gap = (r, same, reg = true) => Math.max(reg ? 1 : 0, (same ? r.own : 0) + r.any - 2);
const train = (r, bytes, k) => k * lone(r, bytes) + (k - 1) * gap(r, true);
// two reads with g no-ops between, the no-ops' own cycles taken off
const pair = (a, b, x, y, g, same, reg = true) => { const L = lone(a, x) + lone(b, y), free = Math.max(L + (reg || g === 1 ? 1 : 0) - Math.max(0, g - 2), lone(b, y) + 3); return Math.max(free, L + gap(a, same, reg) - g); };
// main RAM as one of the two: 6 cycles, and nothing waits before or behind it
const RAM = { d: 1, own: 0, any: 0, wide: 1, step: 0 };
const SPU = 0x200931e1, BIOS = 0x13243f, E2 = 0x70777;
function* rows(t) { const n = (s) => s.trim().split(/\s+/).map((x) => +x.split('+')[0]); let m; const out = []; const L = t.split('\n');
  for (let i = 0; i < L.length; i++) { const s = L[i], o = (v, says, kind) => ({ v, says, kind, line: i + 1, src: s.trim().slice(0, 160) });
    if ((m = /^[DEM] ([\da-f]{8}) ([\da-f]{5}) : ([\d+ ]+)$/.exec(s)) || (m = /^T (cd|spu4?|bios) +cd (\w+) com (\w+) : ([\d+ ]+)$/.exec(s))) { const T = s[0] === 'T', reg = T ? { cd: parseInt(m[2], 16), spu: SPU, spu4: SPU, bios: BIOS }[m[1]] : parseInt(m[1], 16), r = f(reg, parseInt(m[T ? 3 : 2], 16)), v = n(m[T ? 4 : 3]); let k = 0; for (const b of [1, 2, 4]) for (const c of [1, 4]) yield o(v[k++], train(r, b, c), 'width'); }
    else if ((m = /^P (?:(cd|spu|bios) +cd (\w+) com (\w+)|([\da-f]{8}) ([\da-f]{5})) : ([\d+ ]+)$/.exec(s))) { const r = m[1] ? f({ cd: parseInt(m[2], 16), spu: SPU, bios: BIOS }[m[1]], parseInt(m[3], 16)) : f(parseInt(m[4], 16), parseInt(m[5], 16)); const v = n(m[6]); for (let g = 0; g < v.length; g++) yield o(v[g], pair(r, r, 1, 1, g, true), 'gap'); }
    else if ((m = /^X ([\w ,]+?) +(e1 )?([\da-f]{8}) (?:cd (\w+) com )?([\da-f]{5}) : ([\d+ ]+)$/.exec(s))) { const e1 = parseInt(m[3], 16), com = parseInt(m[5], 16), reg = { exp1: e1, e1, exp1h: e1, bios: BIOS, exp2: E2, spu: SPU, cd: parseInt(m[4] || '20843', 16) }; const ram = /ram/.test(m[1]);
      let [a, b] = m[1].split(','), x = 1, y = 1; const w = { b: 1, h: 2, w: 4 }; if (/^e1 [bhw],/.test(m[1])) { x = w[a[3]]; y = w[b]; a = b = 'e1'; } if (a === 'exp1h') x = 2; const v = n(m[6]), na = a.slice(0, 4).replace('exp1', 'e1'), nb = b.replace('exp1', 'e1'); [0, 1, 2, 3, 4, 6, 8].forEach((g, i) => 0 || (v[i] !== undefined && out.push(o(v[i], ram ? pair({ ...(a === 'ram' ? RAM : f(reg[a], com)), own: 0, any: 0 }, b === 'ram' ? RAM : f(reg[b], com), x, y, g, false, false) : pair(f(reg[a], com), f(reg[b], com), x, y, g, na === nb, false), ram ? 'ram' : 'regions')))); yield* out.splice(0); } } }
module.exports = { f, lone, gap, train, pair, rows };
if (require.main === module) { const E = require('./engine.js'); for (const t of ['exp1-read', 'exp1-read2', 'slow-read']) for (const p of E.logs(t)) { const R = {}, bad = []; for (const x of rows(E.text(p))) { const r = (R[x.kind] ??= [0, 0]); r[1]++; if (x.v === x.says) r[0]++; else bad.push(x.v + '/' + x.says + ' ' + x.src); } console.log(p, JSON.stringify(R), bad.slice(0, 7)); } }
