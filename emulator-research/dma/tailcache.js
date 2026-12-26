'use strict';
// finding M53: which cache lines of each tail of mdec-phgate38, -40 and -41 are missing in the printed pass, and how far behind the
// table the command arrives when none is. Steps the loop of the built program instruction by instruction, the MDEC's status always
// "idle, nothing to read", with the 4 KB instruction cache: 256 lines of 4 words, a miss fills from the missed word to the line's end.
const fs = require('fs'), path = require('path'), E = require('./engine.js');
function step(t, fn, printf, args, name) {
  const x = fs.readFileSync(path.join(E.ROOT, 'hwtests/build/mdec-phgate' + t + '.exe')), base = x.readUInt32LE(0x18), len = x.readUInt32LE(0x1c);
  const ram = Buffer.alloc(0x200000); x.copy(ram, base & 0x1fffff, 0x800, 0x800 + len);
  const tag = new Int32Array(256).fill(-1), val = new Uint8Array(256), res = {};
  for (const a0 of args) {
    const r = new Int32Array(34); r[29] = 0x801ff000 | 0; r[31] = 0xdead0 | 0; r[4] = a0;
    let pc = fn >>> 0, npc = pc + 4, clk = 0, calls = 0, cur = null, guard = 0, ld = null;
    while (pc !== 0xdead0) {
      if (++guard > 3e8) throw Error('runs away');
      const li = (pc >>> 4) & 255, w = (pc >>> 2) & 3, tg = (pc & 0x1fffffff) >>> 12; let miss = false;
      if (tag[li] !== tg || !(val[li] >> w & 1)) { miss = true; if (tag[li] !== tg) { tag[li] = tg; val[li] = 0; } for (let k = w; k < 4; k++) val[li] |= 1 << k; clk += 6; }
      clk++;
      const i = ram.readUInt32LE(pc & 0x1fffff), op = i >>> 26, s = i >>> 21 & 31, q = i >>> 16 & 31, d = i >>> 11 & 31, sh = i >>> 6 & 31, f = i & 63, im = i << 16 >> 16, ui = i & 0xffff;
      if (cur) cur.push([pc, miss, op === 43, op === 0 && f === 8, i === 0]);
      const here = pc; pc = npc; npc = (npc + 4) >>> 0; const A = r[s], B = r[q], pend = ld; ld = null; let wr = -1, v = 0;
      const br = (c) => { if (c) npc = (here + 4 + im * 4) >>> 0; };
      const ea = (A + im) >>> 0, io = (ea & 0x1fffffff) >= 0x1f800000 && (ea & 0x1fffffff) < 0x1f810000;
      if (op === 0) switch (f) {
        case 0: wr = d; v = B << sh; break; case 2: wr = d; v = B >>> sh; break; case 3: wr = d; v = B >> sh; break;
        case 4: wr = d; v = B << (A & 31); break; case 6: wr = d; v = B >>> (A & 31); break; case 7: wr = d; v = B >> (A & 31); break;
        case 8: npc = A >>> 0; break;
        case 9: npc = A >>> 0; wr = d; v = here + 8; { const k = calls++; cur = (k & 1) ? (res[name(a0, k >> 1)] = []) : null; if (!cur) cur = []; cur.ret = (here + 8) >>> 0; } break;
        case 16: wr = d; v = r[32]; break; case 18: wr = d; v = r[33]; break;
        case 24: { const m = BigInt(A) * BigInt(B); r[33] = Number(BigInt.asIntN(32, m)); r[32] = Number(BigInt.asIntN(32, m >> 32n)); break; }
        case 25: { const m = BigInt(A >>> 0) * BigInt(B >>> 0); r[33] = Number(BigInt.asIntN(32, m)); r[32] = Number(BigInt.asIntN(32, m >> 32n)); break; }
        case 33: wr = d; v = A + B; break; case 35: wr = d; v = A - B; break; case 36: wr = d; v = A & B; break; case 37: wr = d; v = A | B; break;
        case 38: wr = d; v = A ^ B; break; case 39: wr = d; v = ~(A | B); break; case 42: wr = d; v = A < B ? 1 : 0; break; case 43: wr = d; v = (A >>> 0) < (B >>> 0) ? 1 : 0; break;
        default: throw Error('special ' + f + ' at ' + here.toString(16));
      } else switch (op) {
        case 1: br((q & 1) ? A >= 0 : A < 0); if (q & 16) { wr = 31; v = here + 8; } break;
        case 2: npc = ((here & 0xf0000000) | (i & 0x3ffffff) << 2) >>> 0; break;
        case 3: wr = 31; v = here + 8; npc = ((here & 0xf0000000) | (i & 0x3ffffff) << 2) >>> 0; break;
        case 4: br(A === B); break; case 5: br(A !== B); break; case 6: br(A <= 0); break; case 7: br(A > 0); break;
        case 8: case 9: wr = q; v = A + im; break; case 10: wr = q; v = A < im ? 1 : 0; break; case 11: wr = q; v = (A >>> 0) < (im >>> 0) ? 1 : 0; break;
        case 12: wr = q; v = A & ui; break; case 13: wr = q; v = A | ui; break; case 14: wr = q; v = A ^ ui; break; case 15: wr = q; v = ui << 16; break;
        case 32: case 33: case 35: case 36: case 37: { const n = ea & 0x1fffff; let y;
          if (io) y = (ea & 0xffff) === 0x1120 ? clk & 0xffff : (ea & 0xffff) === 0x1824 ? 0x8004ffff | 0 : 0;
          else y = op === 32 ? ram.readInt8(n) : op === 33 ? ram.readInt16LE(n) : op === 35 ? ram.readInt32LE(n) : op === 36 ? ram[n] : ram.readUInt16LE(n);
          ld = [q, y]; break; }
        case 40: if (!io) ram[ea & 0x1fffff] = B & 255; break; case 41: if (!io) ram.writeUInt16LE(B & 0xffff, ea & 0x1fffff); break; case 43: if (!io) ram.writeInt32LE(B, ea & 0x1fffff); break;
        default: throw Error('op ' + op + ' at ' + here.toString(16));
      }
      if (pend && pend[0] !== wr && pend[0]) r[pend[0]] = pend[1];
      if (wr > 0) r[wr] = v | 0;
      if (cur && pc === cur.ret) cur = null;
      if (pc === printf) { pc = r[31] >>> 0; npc = (pc + 4) >>> 0; }
    }
  }
  return res;
}
const L41 = [4, 8, 16, 24, 32, 40, 48];
const T = { 38: [0x800109c0, 0x800114e4, [0x53, 0x51], (a, i) => String.fromCharCode(a) + ' K ' + i],
  40: [0x80016744, 0x80017220, [0x46, 0x47], (a, i) => String.fromCharCode(a) + ' K ' + i],
  41: [0x8001ac48, 0x8001b704, [0, 1], (a, i) => 'FG'[a] + ' L ' + L41[i / 13 | 0] + ' K ' + i % 13] };
// the CPU chapter's store rules (finding 53): four places in the queue, stores to the chip's registers start 2 or more cycles apart, one
// that had to wait frees its place 3 cycles after its start. c: [.., .., is it a store] an instruction, all cached. How many cycles behind
// the table's last word the command arrives
function gap(c) {
  let t = 0, last = -9, q = []; const at = [];
  for (const e of c) { t++; if (!e[2]) continue;
    let s = Math.max(t, last + 2);
    if (s > t) { q = q.filter((x) => x > t); while (q.length > 3) { t = Math.min(...q); q = q.filter((x) => x > t); } s = Math.max(t, last + 2); if (s > t) q.push(s + 3); }
    at.push(last = s); }
  return at[at.length - 2] - at[at.length - 3];
}
const S = {}, prog = (t) => (S[t] ??= step(t, ...T[t]));
// the rows of one log: [name, F or G (S, Q), K, is all code up to the data store cached, lost | taken | other, cycles behind by the rules]
function rows(test, text) {
  const t = +test.slice(-2), P = prog(t), out = [];
  for (const n in P) { const m = text.match(new RegExp('^' + n + ': (\\w{8})', 'm')); if (!m) continue;
    const c = P[n], st = c.map((e, i) => (e[2] ? i : -1)).filter((i) => i >= 0), cmd = st[st.length - 2];
    out.push([n, n[0], +/K (\d+)$/.exec(n)[1], !c.some((e, i) => e[1] && i <= cmd + 1), { '8304fe00': 'lost', a785ffff: 'taken' }[m[1]] || 'other', gap(c)]); }
  return out;
}
const fits = (r) => (r[5] < 4 ? 'lost' : 'taken') === r[4];
module.exports = { rows, fits };
if (require.main === module) for (const test of ['mdec-phgate38', 'mdec-phgate40', 'mdec-phgate41']) for (const p of E.logs(test)) {
  const R = rows(test, E.text(p)), J = R.filter((r) => r[3] && r[4] !== 'other');
  console.log(p + ': ' + R.length + ' rows, ' + R.filter((r) => !r[3]).length + ' miss a line; of ' + J.length + ' cached ones with a table alone ' + J.filter(fits).length + ' fit; not: ' + J.filter((r) => !fits(r)).map((r) => r[0] + ' ' + r[4] + ' (' + r[5] + ')').join(', ') + '; lost with a missing line: ' + R.filter((r) => !r[3] && r[4] === 'lost').map((r) => r[0]).join(', '));
}
