'use strict';
// Readers of the public logs for check.js: text of one log, recipe -> [{ v, line, src }].
const CALC = {}; const at = (L, i, v) => ({ v, line: i + 1, src: L[i].trim().slice(0, 160) });
CALC.grep = (t, r) => { const re = new RegExp(r.a[0]), L = t.split('\n'), i = L.findIndex((x) => re.test(x)); return [i < 0 ? { v: 0 } : at(L, i, 1)]; };
CALC.nlines = (t, r) => { const re = new RegExp(r.a[0]); return [{ v: t.split('\n').filter((x) => re.test(x)).length }]; };
// how many of a test's rows (lines matching a) hold b
CALC.rows = (t, r) => { const a = new RegExp(r.a[0]), b = new RegExp(r.a[1]); const L = t.split('\n').filter((x) => a.test(x)); return L.length ? [{ v: L.filter((x) => b.test(x)).length }] : []; };
// a histogram "<head> byte N: n polls, mean M" with lines of bin:count behind it (pad-ack-hist, -analog), or "G  17 /ACK byte 2: 1536:7 ..." (pad-ack-gap)
const BINS = {}; function bins(t, head) { const L = t.split('\n'), i = L.findIndex((x) => x.startsWith(head + ':')); if (i < 0) return null; const b = []; let k = i, s = L[i].slice(head.length + 1).replace(/^\s*\d+ polls.*$/, ''); do { for (const m of s.matchAll(/(\d+):(\d+)/g)) b.push([+m[1], +m[2]]); s = L[++k] || ''; } while (/^\s+[<>=\d]/.test(s)); return b.length ? { i, b } : null; }
// places: the bins split where more than 40 cycles are empty; a place holds at least 3 % of the polls
function places(b) { const n = b.reduce((a, x) => a + x[1], 0), c = []; for (const [v, k] of b) { const l = c[c.length - 1]; if (l && v - l[1] <= 40) { l[1] = v; l[2] += k; } else c.push([v, v, k]); } return c.filter((x) => x[2] >= 0.03 * n).map(([lo, hi, k]) => ({ lo, hi: hi + 7, share: 100 * k / n })); }
// a = [head, places | lo | hi | share | mean, which place]
CALC.hist = (t, r) => { const h = bins(t, r.a[0]); if (!h) return []; const L = t.split('\n'); if (r.a[1] === 'mean') { const m = /mean ([\d.]+)/.exec(L[h.i]); return m ? [at(L, h.i, +m[1])] : []; } const c = places(h.b); if (r.a[1] === 'places') return [at(L, h.i, c.length)]; const x = c[r.a[2]]; return x ? [at(L, h.i, x[r.a[1]])] : []; };
// the share of polls in [a[1], a[2]]
CALC.within = (t, r) => { const h = bins(t, r.a[0]); if (!h) return []; let n = 0, k = 0; for (const [v, c] of h.b) { n += c; if (v >= r.a[1] && v <= r.a[2]) k += c; } return [{ v: 100 * k / n }]; };
CALC.polls = (t, r) => { const h = bins(t, r.a[0]); return h ? [{ v: h.b.reduce((a, x) => a + x[1], 0) }] : []; };
// pad-ack-gap's table of means: a = [gap, /ACK | RX, byte]
CALC.gap = (t, r) => { const L = t.split('\n'), re = new RegExp('^  G +' + r.a[0] + ' ' + r.a[1] + ' +(.*)$'), i = L.findIndex((x) => re.test(x) && !/byte/.test(x)); if (i < 0) return []; const v = parseFloat(re.exec(L[i])[1].trim().split(/\s+/)[r.a[2] - 1]); return Number.isNaN(v) ? [] : [at(L, i, v)]; };
// pad-ack-slide: a section's bytes: a = [section, all | none]
CALC.slide = (t, r) => { const L = t.split('\n'), out = []; let on = false; L.forEach((l, i) => { if (/^port/.test(l)) { on = l.startsWith(r.a[0]); return; } const m = on && /all low to N=(\d+),.*none from N=(\d+)/.exec(l); if (m) out.push(at(L, i, +m[r.a[1] === 'all' ? 1 : 2])); }); return out; };
// pad-ack-joint: lines "G  A1 E1 | W2 A2 E2 | ..."; a = [G, what]: a1 = byte 1's /ACK; step = /ACK less the /ACK before it
CALC.joint = (t, r) => { const L = t.split('\n'), out = []; L.forEach((l, i) => { const m = l.trim().split(/[\s|]+/).map(Number); if (m.length !== 12 || m.some(Number.isNaN) || m[0] !== r.a[0] || m.includes(-1)) return; const A = [m[1], m[4], m[7], m[10]]; if (r.a[1] === 'a1') out.push(at(L, i, A[0])); else for (let k = 1; k < 4; k++) out.push(at(L, i, A[k] - A[k - 1])); }); return out; };
// sio-joyreset: a = [section start, row name, field]: in ackpre irq stat9 low (the columns behind the row's name)
CALC.reset = (t, r) => { const L = t.split('\n'), out = []; let on = false; const re = new RegExp('^' + r.a[1].replace(/\+/g, '\\+') + '\\s'); L.forEach((l, i) => { if (/^port/.test(l)) { on = l.startsWith(r.a[0]); return; } if (!on || !re.test(l.trim() + ' ')) return; const m = l.trim().slice(r.a[1].length).match(/-?\d+/g).map(Number); /* in in ackpre irq min max stat9 low min max byte */ out.push(at(L, i, m[{ inpre: 0, inpost: 1, ackpre: 2, irq: 3, stat9: 6, low: 7, tmin: 4, tmax: 5 }[r.a[2]]])); }); return out; };
// multitap-modes: every full read's /ACK line(s); a = [from byte, to byte]; full reads only (35 bytes)
CALC.tap = (t, r) => { const L = t.split('\n'), out = []; L.forEach((l, i) => { if (!/\(35 bytes\)|\(\d+ bytes?\):/.test(l) || !/ff 80 5a/.test(L[i + 1] || '')) return; let s = '', k = i + 1; while (L[k] !== undefined && !/\/ACK:/.test(L[k])) k++; s = L[k].replace(/.*\/ACK:/, ''); while (/^\s+[\d-]/.test(L[k + 1] || '')) s += ' ' + L[++k]; const a = s.trim().split(/\s+/); a.forEach((v, j) => { if (j + 1 >= r.a[0] && j + 1 <= r.a[1] && v !== '-') out.push({ v: +v, line: k + 1, src: L[k].trim().slice(0, 160) }); }); }); return out; };
// sio1-loopback, one byte rows: a = [row pattern, field]: SR0 SR2 RX in cycles; d2 = (SR.2 - SR.0) / bit; dr = (RX - SR.0) / bit
CALC.one = (t, r) => { const L = t.split('\n'), re = new RegExp(r.a[0]), out = []; L.forEach((l, i) => { const m = re.test(l) && /bit +(\d+) +SR\.0 +(\d+) +SR\.2 +(\d+)(?: +RX +(\d+))?/.exec(l); if (!m) return; const [b, s0, s2, rx] = m.slice(1).map(Number); const v = { bit: b, SR0: s0, SR2: s2, RX: rx, d2: (s2 - s0) / b, dr: (rx - s0) / b, s: s0 / b }[r.a[1]]; if (!Number.isNaN(v)) out.push(at(L, i, v)); }); return out; };
// the baud timer field: a = [first | second | step] : value just after the BAUD write, value later, cycles a count
CALC.baud = (t, r) => { const m = /^ +(\d+) at (\d+) cycles after the BAUD write, +(\d+) at (\d+)/m.exec(t); if (!m) return []; const [, a, ta, b, tb] = m.map(Number); return [{ v: { first: a, second: b, step: (tb - ta) / (a - b) }[r.a[0]] }]; };
// a list of numbers behind a label
CALC.list = (t, r) => { const L = t.split('\n'), re = new RegExp(r.a[0]), i = L.findIndex((x) => re.test(x)); if (i < 0) return []; return L[i].replace(re, '').trim().split(/\s+/).map(Number).slice(r.a[1] ?? 0, r.a[2] ?? undefined).map((v) => at(L, i, v)); };
// card-busy: the last delay without and the first with an /ACK in each sweep: a = [off | on]
CALC.busy = (t, r) => { const L = t.split('\n'), out = []; L.forEach((l, i) => { if (!/^B rep/.test(l)) return; const x = [...l.matchAll(/(\d+):([A-])/g)].map((m) => [+m[1], m[2] === 'A']); const on = x.find((y) => y[1])[0], off = x.filter((y) => !y[1]).pop()[0]; out.push(at(L, i, r.a[0] === 'on' ? on : off)); }); return out; };
// pad-ack-gap: byte b's /ACK less RX at every gap that has both: a = [byte]
CALC.gapall = (t, r) => [0, 17, 34, 51, 68, 85, 102, 119, 272, 680].flatMap((g) => CALC.gapd(t, { a: [g, r.a[0]] }));
// card-fetch2: of all data bytes of the reads in a port, the share (%) whose /ACK only the latch had seen
CALC.latch = (t, r) => { let port = 0, n = 0, k = 0; for (const l of t.split('\n')) { let m = /^port (\d), frame/.exec(l); if (m) port = +m[1]; m = /^  data .*\((\d+) acks, \d+ silent, (\d+) latch only/.exec(l); if (m && port === r.a[0]) { n += +m[1]; k += +m[2]; } } return n ? [{ v: 100 * k / n }] : []; };
// SIO_STAT words of sio1-cannon: the timer field, bits 11-15
CALC.field = (t) => { const L = t.split('\n'), out = []; L.forEach((l, i) => { const m = /^N +\d+: STAT (\w+) .*after (\w+)/.exec(l); if (m) for (const w of [m[1], m[2]]) out.push(at(L, i, parseInt(w, 16) >> 11)); }); return out; };
// finding 30's second rule on the logs (falsestart.js): a = [ok | n, ticks without a look | 'none'] or ['quiet', bit length]
CALC.stop = (t, r, c) => { const F = require('./falsestart.js'), [w, k] = r.a; if (w === 'quiet') { const v = F.quiet(t, k); return v ? [{ v }] : []; } const W = k === 'none' ? null : k, x = r.test === 'sio1-stim' ? F.stim(c.p, t, W) : F.rates(t, W, F.PPM[c.unit]); return x && x.n ? [{ v: x[w] }] : []; };
module.exports = CALC;
// pad-ack-gap: /ACK less RX, both means of the same gap and byte: a = [gap, byte]
CALC.gapd = (t, r) => { const a = CALC.gap(t, { a: [r.a[0], '/ACK', r.a[1]] })[0], b = CALC.gap(t, { a: [r.a[0], 'RX', r.a[1]] })[0]; return a && b ? [{ ...a, v: a.v - b.v }] : []; };
// a third-party card's cut writes (card-commit "F trial"): cut after n bytes past the address; the bytes the broken read behind it got back, less 132 - n: a = [check]
CALC.cutrule = (t) => { const L = t.split('\n'), out = []; L.forEach((l, i) => { const m = /after=(\d+) bad=\d: .*read \d broken, replies=(\d+)/.exec(l); if (m) out.push(at(L, i, +m[2] - (132 - +m[1]))); }); return out; };
// sio1-sample / -sample64 against finding 30's rule: a = [B, lo, hi, ok | n | pct]
CALC.sampler = (t, r) => { const S = require('./sampler.js'); if (!S.rows(t).length) return []; const x = S.score(t, r.a[0], r.a[1], r.a[2]); return [{ v: r.a[3] === 'pct' ? 100 * x.ok / x.n : x[r.a[3]] }]; };
CALC.need = (t, r) => { const S = require('./sampler.js'); if (!S.rows(t).length) return []; return [{ v: S.need(t, r.a[0])[r.a[1]] }]; };
// sio1-cannon: of the bursts of more than 8 bytes, how many read back the first seven and the last one sent; a = [ok | n | small]
CALC.cannon = (t, r) => { const L = t.split('\n').filter((l) => /^N +\d+: STAT/.test(l)); if (!L.length) return []; let n = 0, ok = 0, small = 0; L.forEach((l, i) => { const m = /^N +(\d+): STAT \w+ -> got +(\d+): ([0-9a-f ]+)\|/.exec(l), N = +m[1], b = m[3].trim().split(/\s+/).map((x) => parseInt(x, 16)), base = 10 * i; const want = Array.from({ length: N }, (_, k) => (base + 1 + k) & 255), exp = N <= 8 ? want : [...want.slice(0, 7), want[N - 1]]; const hit = b.length === exp.length && b.every((v, k) => v === exp[k]); if (N > 8) { n++; if (hit) ok++; } else if (hit) small++; }); return [{ v: { ok, n, small }[r.a[0]] }]; };
