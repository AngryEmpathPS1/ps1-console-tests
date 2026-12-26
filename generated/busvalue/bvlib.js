'use strict';
// experiments/busvalue/bvlib.js - the bus-latch probes' shared half (2026-11-15, the busValue side session). A probe is a list of
// hand-written cases for the fuzzer's host (hwtests/fuzz-all, the lite host: time and registers of a cold and a warm run of each
// case, from the locked start), run twice on every console through the console queue and once on a core.
//   - Every filler is a TAGGED no-op, `ori $0,$0,1000h+i` (i the word's index in the case): an I-cache fill's last word then says
//     which line it was, where a plain nop says 0. The case carries its own jr ra and pads two lines past it, so no fill reads the
//     previous case's leftovers (the host copies every case to one address: the words past a short case are the last one's).
//   - Every case starts with a RAM load of 99AABBCCh and four fillers, so the latch starts known (mdecbus3's prelude).
// Registers: s0 DATA (cached), s3 DATA (uncached), s1 1F801000h, s2 the scratchpad; the case's own: at v0 v1 a0-a3 t0-t9 s4-s7.
const path = require('path'), fs = require('fs');
if (!process.argv.some((a) => a.startsWith('--night='))) process.argv.push('--night=2026-11-13');
const F = require('../../tools/fuzzall.js');
const REPO = F.REPO, sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const I = (op, rs, rt, imm) => ((op << 26) | (rs << 21) | (rt << 16) | (imm & 0xFFFF)) >>> 0;
const Rr = (rs, rt, rd, sh, fn) => ((rs << 21) | (rt << 16) | (rd << 11) | (sh << 6) | fn) >>> 0;
const REG = { zero: 0, at: 1, v0: 2, v1: 3, a0: 4, a1: 5, a2: 6, a3: 7, t0: 8, t1: 9, t2: 10, t3: 11, t4: 12, t5: 13, t6: 14, t7: 15, s0: 16, s1: 17, s2: 18, s3: 19, s4: 20, s5: 21, s6: 22, s7: 23, t8: 24, t9: 25, sp: 29, ra: 31 };
const VGN = ['time', 'at', 'v0', 'v1', 'a0', 'a1', 'a2', 'a3', 't0', 't1', 't2', 't3', 't4', 't5', 't6', 't7', 's4', 's5', 's6', 's7', 't8', 't9', 'hi', 'lo'];
const TAG = 0x34001000, JR_RA = 0x03E00008, FILL = null;   // FILL in a word list: a tagged no-op, numbered when the case is laid out
const A = 0x99AABBCC, B = 0x11223344, D = 0x13572468;
/* the presets every case gets: DATA+40h = B, +44h = 55667788h, +48h = A; t0 = D (the stored word), t2 = a GP0 NOP with a body,
 * t3 / t4 DICR values, t5 a DPCR value with the host's channels on, t7 an I_MASK value, v0 / v1 multiply operands */
const OVER = [[0x10, B], [0x11, 0x55667788], [0x12, A], [(2 << 28) | REG.t0, D], [(2 << 28) | REG.t2, 0x00ABCDEF], [(2 << 28) | REG.t3, 0x00550015],
  [(2 << 28) | REG.t4, 0x7F000000], [(2 << 28) | REG.t5, 0x0B0D0B99], [(2 << 28) | REG.t7, 0x00000468], [(2 << 28) | REG.v0, 0x7654321F], [(2 << 28) | REG.v1, 0x6DCBA987],
  [(2 << 28) | REG.t6, 0x5EADBEEF]];
/* lay a case out: prelude, `pre` fillers (4 or more), the body, a filler, jr ra, its slot, then fillers to the line's end and a line more */
function lay(body, { pre = 4, prelude = true } = {}) {
  const w = [...(prelude ? [I(35, REG.s0, REG.t1, 0x48)] : []), ...Array(pre).fill(FILL), ...body, FILL, JR_RA, FILL];
  while (w.length % 4) w.push(FILL);
  for (let i = 0; i < 4; i++) w.push(FILL);
  return w.map((x, i) => (x === FILL ? (TAG | i) >>> 0 : x >>> 0));
}
const tagOf = (v) => { const n = parseInt(v, 16) >>> 0; return (n & 0xFFFFF000) >>> 0 === TAG ? n & 0xFFF : -1; };
class Probe {
  constructor(name) { this.name = name; this.cases = []; this.meta = []; }
  /* add a case: `watch` the registers whose values are the answer */
  add(key, body, watch, opts = {}) {
    const id = this.cases.length + 1, words = lay(body, opts);
    this.cases.push({ id, seed: 7, mode: 'mdec', ops: [{ part: 'mdec', kind: 'bv', words, over: [...OVER, ...(opts.over || [])] }] });
    this.meta.push({ id, key, watch, words: words.map((x) => x.toString(16).padStart(8, '0')), pre: opts.pre === undefined ? 4 : opts.pre, note: opts.note || '' });
  }
  exe() {
    const f = path.join(__dirname, this.name + '.exe');
    fs.writeFileSync(f, F.buildExe(this.cases, { regsOnly: true, base: path.join(F.FZ_DIR, 'fuzz-all-host-lite.exe') }));
    return f;
  }
  /* the consoles, through the queue: the exe and a copy of it, so a case a console does not repeat is seen */
  async consoles(ports, { lane = 'normal', why = '' } = {}) {
    const exe = this.exe(), again = exe.replace(/\.exe$/, '-again.exe');
    fs.copyFileSync(exe, again);
    const rel = (f) => path.relative(REPO, f).split(path.sep).join('/');
    const id = `${new Date().toISOString().replace(/\D/g, '').slice(0, 17)}-${this.name}-${process.pid % 1000}`;
    const job = { tests: [rel(exe), rel(again)], consoles: ports.map(Number), args: ['--lock=0', '--raw'], out: `console-logs/{date}-{model}-${this.name}`,
      name: this.name, requester: 'local_busvalue', deterministic: true, timeout: 90 + this.cases.length, lane, ...(why ? { why } : {}) };
    const jobs = path.join(REPO, 'console-queue', 'jobs');
    fs.writeFileSync(path.join(jobs, id + '.tmp'), JSON.stringify(job, null, 1));
    fs.renameSync(path.join(jobs, id + '.tmp'), path.join(jobs, id + '.json'));
    console.log(`queued ${id} (${this.cases.length} cases) on ${ports.join(', ')}`);
    const resF = path.join(REPO, 'console-queue', 'results', id + '.json');
    while (!fs.existsSync(resF)) await sleep(3000);
    await sleep(500);
    const r = JSON.parse(fs.readFileSync(resF, 'utf8'));
    const out = {};
    for (const run of r.runs || []) {
      const logs = (run.logs || []).map((lf) => path.join(REPO, lf)).filter((f) => fs.existsSync(f)).map((f) => F.parseLog(fs.readFileSync(f, 'latin1')));
      console.log(`  ${run.model} (port ${run.port}): exit ${run.code}, ${logs.length} logs${run.error ? ' ' + run.error : ''}`);
      if (logs.length) out[run.model] = this.table(logs);
    }
    const jf = path.join(__dirname, this.name + '.json');
    const old = fs.existsSync(jf) ? JSON.parse(fs.readFileSync(jf, 'utf8')) : { consoles: {} };
    fs.writeFileSync(jf, JSON.stringify({ probe: this.name, job: id, meta: this.meta, consoles: { ...old.consoles, ...out } }));
    return out;
  }
  /* per case: { reg: [cold, warm] } from a log, and rep = the second log says the same (when there is one) */
  table(logs) {
    const t = {};
    for (const m of this.meta) {
      const v = logs[0].verbose.get(m.id), w = logs[1] && logs[1].verbose.get(m.id);
      if (!v || !v.VG0 || !v.VG1) continue;
      const row = { time: [+v.VG0[0], +v.VG1[0]], rep: true };
      for (const r of m.watch) {
        const i = VGN.indexOf(r);
        row[r] = [v.VG0[i], v.VG1[i]];
        if (w && w.VG0 && (w.VG0[i] !== v.VG0[i] || w.VG1[i] !== v.VG1[i])) row.rep = false;
      }
      if (w && w.VG0 && (w.VG0[0] !== v.VG0[0] || w.VG1[0] !== v.VG1[0])) row.trep = false;
      t[m.key] = row;
    }
    return t;
  }
  async emu(core, env = {}) {
    const exe = this.exe();
    const tag = path.basename(path.dirname(path.resolve(core))) + (Object.keys(env).length ? '-' + Object.entries(env).map(([k, v]) => k.replace(/^PSX_CB_/, '') + v).join('_') : '');
    const r = await F.runOn('emu', exe, path.join(REPO, 'scratch', 'busv', this.name + '-' + tag), Object.assign({ PSX_CORE: path.resolve(core) }, env));
    if (!/Done\./.test(r.text)) throw new Error('the core did not finish: ' + String(r.out).split('\n').slice(-3).join(' | '));
    return this.table([F.parseLog(r.text)]);
  }
  saved() { const f = path.join(__dirname, this.name + '.json'); return fs.existsSync(f) ? JSON.parse(fs.readFileSync(f, 'utf8')).consoles : {}; }
}
/* what a latch value is, for a table */
function name(v) {
  const n = parseInt(v, 16) >>> 0, t = tagOf(v);
  if (t >= 0) return 'f' + t;
  if (n === A) return 'A'; if (n === B) return 'B'; if (n === D) return 'D'; if (n === 0x55667788) return 'B2';
  if (n === JR_RA) return 'jr'; return n.toString(16);
}
module.exports = { F, I, Rr, REG, VGN, FILL, TAG, JR_RA, A, B, D, Probe, lay, tagOf, name, REPO };
