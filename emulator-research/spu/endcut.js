// hwtests/spu-endcut's C rows (N blocks of a constant, the last flagged end without repeat): the ring index of the last sound, against voice.js. The J rows cannot be read: the envelope's one decay step ends their search.
const V = require('./voice.js');
function rows(text) { let N = 3; return [...text.matchAll(/^C(?: (\d+))? ([0-9a-f]{3,4}) (\d+) (\d+)\r?$/gm)].map((m) => ({ N: m[1] ? +m[1] : N, pitch: parseInt(m[2], 16), first: +m[3], last: +m[4], src: m[0] })); }
const memo = {}; function last(N, pitch, first) { const k = [N, pitch].join(); if (!memo[k]) { const ram = new Uint8Array(16 * 16); for (let b = 0; b < N; b++) { ram[b * 16 + 1] = b === N - 1 ? 1 : 0; for (let i = 2; i < 16; i++) ram[b * 16 + i] = 0x44; } memo[k] = V.run({ ram, start: 0, pitch, adsr1: 0xF, adsr2: 0x1FC0, onset: 8, c: 0, len: 900 }).cut - 1 - 8; } return first + memo[k]; }
const score = (text) => { const R = rows(text).filter((r) => last(r.N, r.pitch, r.first) < 512); // a sound that outlasts the 512 samples read has no end to compare
  return { n: R.length, ok: R.filter((r) => last(r.N, r.pitch, r.first) === r.last).length, bad: R.filter((r) => last(r.N, r.pitch, r.first) !== r.last).map((r) => r.src + ' want ' + last(r.N, r.pitch, r.first)) }; };
module.exports = { rows, score };
if (require.main === module) { const E = require('../engine.js').as('spu'); for (const p of E.logs('spu-endcut')) { const s = score(E.text(p)); console.log(E.unitOf(p), s.ok + '/' + s.n, s.bad.slice(0, 5).join('; '), p); } }
