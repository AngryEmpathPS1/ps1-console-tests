'use strict';
// The reverb unit from its rules alone: psx-spx's register names and order, with the arithmetic written out, against the work area that
// spu-reverb and spu-reverb-edge read back. Nothing here is from the emulator. `node reverb.js` scores every log; `node reverb.js ablate`.
const E = require('../engine.js').as('spu'), V = require('./voice.js');
const s16 = (x) => x << 16 >> 16, cl = (x) => x < -32768 ? -32768 : x > 32767 ? 32767 : x;
const FIR = (() => { const h = [-1, 0, 2, 0, -0xA, 0, 0x23, 0, -0x67, 0, 0x10A, 0, -0x268, 0, 0x534, 0, -0xB90, 0, 0x2806]; return [...h, 0x4000, ...h.slice().reverse()]; })();
const SMALL = [0x33, 0x25, 0x70F0, 0x4FA8, 0xBCE0, 0x4410, 0xC0F0, 0x9C00, 0x5280, 0x4EC0, 0x3E4, 0x31B, 0x3A4, 0x2AF, 0x372, 0x266, 0x31C, 0x25D, 0x25C, 0x18E,
    0x22F, 0x135, 0x1D2, 0xB7, 0x18F, 0xB5, 0xB4, 0x80, 0x4C, 0x26, 0x8000, 0x8000];
const NAMES = ['dAPF1', 'dAPF2', 'vIIR', 'vCOMB1', 'vCOMB2', 'vCOMB3', 'vCOMB4', 'vWALL', 'vAPF1', 'vAPF2', 'mLSAME', 'mRSAME', 'mLCOMB1', 'mRCOMB1', 'mLCOMB2', 'mRCOMB2',
    'dLSAME', 'dRSAME', 'mLDIFF', 'mRDIFF', 'mLCOMB3', 'mRCOMB3', 'mLCOMB4', 'mRCOMB4', 'dLDIFF', 'dRDIFF', 'mLAPF1', 'mRAPF1', 'mLAPF2', 'mRAPF2', 'vLIN', 'vRIN'];
// K: knobs. m = one product's shift; the sum of m-shifted products is then shifted (15 - m) more.
const BASE = { m: 14, neg: 'sat', iir: 'wide', firEach: 14, clampFir: 1 };
function step(M, size, cur, r, side, x, K) {
    const L = side === 0, at = (reg, d) => { let a = cur + reg * 4 + (d || 0); a %= size; if (a < 0) a += size; return a; };
    const rd = (reg, d) => M[at(reg, d)], wr = (reg, v) => { M[at(reg, 0)] = v; };
    const m = K.m, h = 15 - m, P = (a, b) => K.exact ? a * b : Math.floor(a * b / (1 << m)), Q = (a) => K.exact ? Math.floor(a / 32768) : a >> h;
    const g = (l, rr) => L ? r[l] : r[rr];
    const inp = (src) => cl(Q(P(rd(src), r.vWALL) + P(x, L ? r.vLIN : r.vRIN)));
    const hist = (v) => r.vIIR === -32768 ? (K.iir === 'wide' ? (v === -32768 ? 0 : (K.exact ? v * -65536 : v * -65536 / (1 << m) * (K.iirSign || 1))) : 0) : P(v, K.odd ? 32768 - r.vIIR : (32768 - r.vIIR) & ~1); // the history's weight has bit 0 clear: at vIIR 7FFFh it is 0 (spu-reverb-in, spu-cdmix)
    const iir = (src, dst) => { const a = inp(src); return cl(Q(P(a, r.vIIR) + hist(rd(dst, -1)))); };
    const same = iir(g('dLSAME', 'dRSAME'), g('mLSAME', 'mRSAME')), diff = iir(g('dRDIFF', 'dLDIFF'), g('mLDIFF', 'mRDIFF'));
    wr(g('mLSAME', 'mRSAME'), same); wr(g('mLDIFF', 'mRDIFF'), diff);
    let c = P(rd(g('mLCOMB1', 'mRCOMB1')), r.vCOMB1) + P(rd(g('mLCOMB2', 'mRCOMB2')), r.vCOMB2) + P(rd(g('mLCOMB3', 'mRCOMB3')), r.vCOMB3) + P(rd(g('mLCOMB4', 'mRCOMB4')), r.vCOMB4);
    if (K.combClamp) { c = cl(Q(c)); c = K.exact ? c * 32768 : c << h; }
    const neg = (v) => v === -32768 ? (K.neg === 'sat' ? 32767 : -32768) : -v;
    const a1 = g('mLAPF1', 'mRAPF1'), a2 = g('mLAPF2', 'mRAPF2'), f1 = rd(a1, -r.dAPF1 * 4), f2 = rd(a2, -r.dAPF2 * 4);
    const v1 = cl(Q(c + P(f1, neg(r.vAPF1)))); wr(a1, v1);
    let v2;
    if (K.apfOne) { v2 = cl(Q(P(v1, r.vAPF1)) + f1); v2 = cl(v2 + Q(P(f2, neg(r.vAPF2)))); }                                    // psx-spx: one full 16-bit result after the other
    else v2 = cl(f1 + Q(P(v1, r.vAPF1) + P(f2, neg(r.vAPF2))));
    wr(a2, v2);
    return cl(f2 + Q(P(v2, r.vAPF2)));
}
// input: the 44.1 kHz samples of each side, from 45 samples before the voice starts; steps: how many reverb steps ran.
function run(preset, input, o, k) {
    const K = { ...BASE, ...k }, r = {}; NAMES.forEach((n, i) => { r[n] = /^v/.test(n) ? s16(preset[i]) : preset[i]; });
    const size = 0xFA0, M = new Int32Array(size), D = o.dc === undefined ? null : o.dc; let cur = o.cur || 0;
    const X = (n) => D !== null && n > 200 ? D : (input[n] || 0);
    for (let s = 0; s < o.steps; s++) {
        for (const side of [0, 1]) {
            if (s === o.steps - 1 && side === 1 && o.half) break;
            const n = 2 * s + (K.same ? 0 : K.swap ? 1 - side : side) + o.phase; let a = 0; for (let i = 0; i < 39; i++) { const p = FIR[i] * X(n - i); a += K.firEach ? p >> K.firEach : p; }
            let x = K.firEach ? a >> (15 - K.firEach) : Math.floor((a + (K.firAdd || 0)) / 32768); if (K.clampFir) x = cl(x);
            step(M, size, cur, r, side, x, K);
        }
        cur = (cur + 1) % size;
    }
    return M;
}
const PRE = { CONTROL: SMALL, APF: SMALL.map((v, i) => i === 8 || i === 9 ? 0x8000 : v), APF1: SMALL.map((v, i) => i === 8 ? 0x8000 : v), IIR: SMALL.map((v, i) => i === 2 ? 0x8000 : v), '': SMALL };
function impulse() {                                              // the test's sample through the voice rules: one 7000h in block 1, volume 3FFFh
    const ram = new Uint8Array(0x1000 + 64); ram[0x1000 + 18] = 7; ram[0x1000 + 33] = 7;
    return ram;
}
function parse(t) {                                               // {name, area (all 4,000 halfwords), sum}
    const out = []; let c = null;
    for (const l of t.split(/\r?\n/)) {
        let m;
        if ((m = /^(\w*) ?IMPULSE, 1,000\.5 steps: (\d+) non-zero halfwords, checksum (\w+)/.exec(l))) { c = { name: m[1], nz: +m[2], sum: m[3], a: new Int32Array(0xFA0) }; out.push(c); }
        else if (c && (m = /^ +([0-9a-f]{5}):((?: [0-9a-f]{4}){16})/.exec(l))) { const b = (parseInt(m[1], 16) - 0x7E0C0) / 2; m[2].trim().split(' ').forEach((v, i) => { c.a[b + i] = s16(parseInt(v, 16)); }); }
        else if (/^\w/.test(l) || /DC/.test(l)) c = null;
    }
    return out;
}
const sum = (M) => { let s = 0; for (let i = 0; i < M.length; i++) s = (Math.imul(s, 31) + (M[i] & 0xFFFF)) >>> 0; return s.toString(16).padStart(8, '0'); };
module.exports = { run, parse, sum, PRE, impulse, FIR, SMALL, step, BASE, cl, s16 };
const vin = (() => { const q = V.run({ ram: impulse(), start: 0x1000, pitch: 0x1000, adsr1: 0x000F, adsr2: 0, onset: 60, c: 0, len: 200 }); return [...q.ring].map((x) => (x * 0x7FFE) >> 15); })();
module.exports.vin = vin;
// The area after the impulse for each start phase: which of its two halves the step is in when the voice starts, and where the test's clearing of SPUCNT bit 7 falls.
const PH = []; for (const phase of [51, 52, 53, 54, 55]) for (const steps of [1000, 1001]) for (const half of [0, 1]) PH.push({ phase, steps, half });
const cache = {};
const table = (name, k) => cache[name + JSON.stringify(k || {})] ??= PH.map((o) => { const M = run(PRE[name], vin, o, k); return { o, M, sum: sum(M) }; });
// one parsed impulse section against the rules: halfwords equal of 4,000 and the phase that gives it
function score(c, k) { let b = null; for (const x of table(c.name, k)) { let ok = 0; for (let i = 0; i < 0xFA0; i++) if (x.M[i] === c.a[i]) ok++; if (!b || ok > b.ok) b = { ok, o: x.o, sum: x.sum }; } return b; }
const ABL = [['>>15 each', { m: 15 }], ['exact sum, one >>15', { exact: 1 }], ['comb sum clamped first', { combClamp: 1 }], ['APF2 input made in two clamped steps', { apfOne: 1 }], ['FIR products >>15 each', { firEach: 15 }], ['FIR summed exactly, >>15', { firEach: 0 }], ['-(-8000h) wraps to 8000h', { neg: 'wrap' }], ['vIIR 8000h: 8000h - vIIR taken as 0', { iir: 'zero' }], ['right side one sample earlier than left', { swap: 1 }], ['both sides from the same samples', { same: 1 }]];
Object.assign(module.exports, { table, score, ABL, PH });
if (require.main === module) {
    if (process.argv[2] === 'ablate') { const R = parse(E.text(E.logs('spu-reverb-edge').find((x) => E.unitOf(x) === '9001'))); for (const [n, k] of [['the rule', {}], ...ABL]) console.log(n.padEnd(44), R.map((c) => c.name + ' ' + score(c, k).ok).join('  ')); }
    else for (const t of ['spu-reverb-edge', 'spu-reverb']) for (const p of E.logs(t)) console.log(t, E.unitOf(p).padEnd(8), parse(E.text(p)).map((c) => { const b = score(c); return c.name + ' ' + b.ok + ' ' + (sum(c.a) === c.sum ? 'read' : 'PARTLY READ') + ' ' + c.sum + ' ' + JSON.stringify(b.o); }).join(' | '));
}
