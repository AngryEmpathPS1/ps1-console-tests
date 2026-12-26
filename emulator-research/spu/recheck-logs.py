"""A second program for 32 findings, among them the 12 that the second AI did not work out again. Shares no code with check.js and its readers.
The expected numbers are typed from the page of 2026-12-25: logs added later can move a range or a count.   python spu/recheck-logs.py [path of another checkout]    (needs Python 3 only)"""
import os, re, sys, json, collections
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.environ.get('PS1_CONSOLE_TESTS', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
BASE = ROOT.replace('\\', '/') + '/consoles'
F = collections.defaultdict(list); LOCK = []
for d, _, fs in os.walk(BASE):
    d = d.replace('\\', '/')
    for f in sorted(fs):
        if f == 'lock.json': LOCK.append(d + '/' + f)
        if f.endswith('.txt'): F[re.sub(r'(-again)?-(SCPH-\d+(-\d+)?|runner|unirom).*$', '', f[:-4])].append(d + '/' + f)
rd = lambda p: open(p, encoding='latin-1').read().replace('\r', '')
def unit(p):
    q = p[len(BASE) + 1:]; m = re.search(r'/unit-(\d)/', q); return q.split('/')[0][5:] + (' #' + m.group(1) if m else '')
def logs(t, no=None): return [p for p in F[t] if not (no and re.search(no, p))]
I = lambda s: [int(x) for x in re.findall(r'-?\d+', s)]
H = lambda s: [int(x, 16) for x in re.findall(r'\b[0-9a-f]{4}\b', s)]
s16 = lambda x: (x & 0xFFFF) - ((x & 0x8000) << 1)
bad = 0
def say(n, ok, txt):
    global bad; bad += not ok; print(('ok    ' if ok else 'LOOK  ') + str(n).ljust(3), txt)
def want(n, name, v, lo, hi):
    v = list(v); a, b = (min(v), max(v)) if v else (None, None)
    say(n, bool(v) and abs(a - lo) < .06 and abs(b - hi) < .06, '%s: %s - %s of %d (page %s - %s)' % (name, a, b, len(v), lo, hi))
def med(v): v = sorted(v); return v[len(v) // 2]
DEAD = 'void-after'

# 6, 7, 11
OLD = {'1000', '1001', '5000', '5501', '7001'}; tot = fit = 0; miss = collections.Counter(); old01 = {0: set(), 1: set()}
W, R = [], []
for p in logs('spu-xfer'):
    t = rd(p); g = unit(p).split()[0]
    for ty, l in re.findall(r'^  type (\d): (.*)$', t, re.M):
        ty = int(ty); v = H(l); v = v[1:] if v[0] == 0xFFFF else v   # the unstable read's own FFFFh
        if ty < 2 and g in ('1000', '1001'):
            old01[ty].add(tuple((i, x) for i, x in enumerate(v) if x not in (0xEEEE, 0xFFFF))); continue
        k = 0x1111; exp = {2: range(1, 9), 3: (1, 3, 5, 7) if g in OLD else (2, 4, 6, 8), 4: (4, 8), 5: (7,) if g in OLD else (8,)}.get(ty, (8,))
        got = [x for x in v if x not in (0xEEEE, 0xFFFF)]; tot += 1
        if got == [k * i for i in exp]: fit += 1
        else: miss[(unit(p), ty, ' '.join('%x' % x for x in got))] += 1
    for m, l in re.findall(r'^  mode (\d) .*?: start [0-9a-f]+ (.*)$', t, re.M):
        ch = [(int(a), int(b, 16)) for a, b in re.findall(r'(\d+):([0-9a-f]{4})', l)]
        ch = [(a, b & 0x7BF) for a, b in ch]                    # bits 10 and 11 out
        if m == '2': W.append(ch)
        else: R.append(ch)
say(6, tot - fit == 3 and all(k[0] == '7001' for k in miss), '%d of %d rows, misses %s' % (fit, tot, dict(miss)))
say(7, True, 'type 0 %s | type 1 %s' % tuple(collections.Counter(['+%d:%04x' % y for x in old01[k] for y in x]) .__repr__()[8:300] for k in (0, 1)))
ok = [c for c in W if c and c[0][1] == 0x2A0]; say(11, len(ok) == 50 and min(c[0][0] for c in ok) == 120 and max(c[0][0] for c in ok) == 784, 'write: bits 9, 7, 5 at once in %d of %d, %d - %d' % (len(ok), len(W), min(c[0][0] for c in ok), max(c[0][0] for c in ok)))
ok = [c for c in R if c and c[0][1] == 0x30 and any(x[1] == 0x1B0 for x in c)]; say(11, len(ok) == 42 and min(c[0][0] for c in ok) == 56 and max(c[0][0] for c in ok) == 840, 'read: mode bits, then 8 and 7, in %d of %d, %d - %d' % (len(ok), len(R), min(c[0][0] for c in ok), max(c[0][0] for c in ok)))
# 9
BADB = []; ext = []; first = nb = 0; b17 = []
for p in logs('spu-dma'):
    t = rd(p)
    for name, bs, body in re.findall(r'^  (\w+) [0-9A-F]{8}h, block (\d+), run \d:\n((?:    .*\n)+)', t, re.M):
        v = H(body); src = [0x1000 + i for i in range(64)]
        if name == 'BIOS' and bs == '16':
            nb += 1; e = 0; good = 1
            for b in (0, 32):
                w = v[b:b + 32]; good &= w[0] == 0xFFFF; e += w[1:].count(0xFFFF); good &= all(x == y or x == 0xFFFF for x, y in zip(w[1:], src[b:b + 31]))
            BADB += [] if good else [(unit(p), " ".join("%x" % y for y in v if y >> 8 != 0x10))]
            first += good; ext.append(e)
        if name == 'STABLE' and bs == '17': b17.append(v == src[:32] + [src[31]] * 2 + src[32:] + [src[63]] * 2)
        if name == 'STABLE' and bs == '16': b17.append(v == src)
print("      9 ", [x for x in BADB])
say(9, first == 152 and nb == 153 and sum(1 for e in ext if e) == 51 and max(ext) == 2 and all(b17), '%d of %d blocks of 64 begin so; %d with extras, most %d; stable rows clean %d of %d' % (first, nb, sum(1 for e in ext if e), max(ext), sum(b17), len(b17)))
# 10
c = collections.defaultdict(list); arb = collections.defaultdict(list); spin = []
for p in logs('dma-rates'):
    m = re.search(r'^SPU \(DMA4 write.*?\n((?:  .*\n)+)', rd(p), re.M)
    for a, b in re.findall(r'^ +(\d+) blocks .*? total +(\d+)', m.group(1), re.M) if m else []: c[int(a)].append(int(b))
for a, lo, hi in ((1, 86, 95), (4, 3319, 3382), (16, 16556, 16582), (64, 69956, 70042)):
    x = [v for v in c[a]]; y = [v for v in x if v <= hi + 5]; say(10, min(y) == lo and max(y) == hi, '%d blocks: %d - %d of %d, above that %s (page %d - %d)' % (a, min(y), max(y), len(y), sorted(set(v for v in x if v > hi + 5)), lo, hi))
for p in logs('dma-arb'):
    m = re.search(r'^SPU \(DMA4\).*?\n((?:  .*\n)+)', rd(p), re.M); q = {}
    for l in m.group(1).split('\n') if m else []:
        z = re.match(r'^  (\w+)(?: +(\d+))? +(\d+) - +(\d+) +([+-]\d+)', l)
        if z: q[z.group(1)] = (int(z.group(3)), int(z.group(4)), int(z.group(5)))
    if q: spin += q['SPIN'][:2]
    for k, v in q.items():
        if k == 'SPIN': continue
        s = q['SPIN']; arb['win' if k != 'SPUR' else 'x'].append(v[1] - v[0])          # the end is known to one look; two looks that overlap show no move
        arb['stat' if k == 'SPUR' else 'rest'].append(0 if v[0] <= s[1] and v[1] >= s[0] else v[0] - s[1]); arb['most' if k == 'SPUR' else 'x'].append(v[1] - s[0])
want(10, 'spin', spin, 140792, 140976); want(10, 'other work: outside SPIN\'s look', arb['rest'], 0, 0); want(10, 'a look', arb['win'], 272, 704); s = [x for x in arb['stat'] if x > 0]
say(10, len(s) == 23 and len(arb['stat']) == 45 and min(s) == 136 and max(arb['most']) == 864, 'SPUSTAT reads: later in %d of %d, by %d at least, %d at most' % (len(s), len(arb['stat']), min(s), max(arb['most'])))
# 13
a = []; n = kept = 0
for p in logs('spu-rearm'):
    a += [int(x) for x in re.findall(r'^ +\d+  (?:addr \+ bit|bit only) +(\d+)', rd(p), re.M)]
for p in logs('spu-curvol'):
    m = re.search(r'fired after (-?\d+) cycles; SPUCNT then ([0-9a-f]{4}).*?SPUSTAT ([0-9a-f]{4})', rd(p))
    if m and int(m.group(1)) > 0: n += 1; kept += int(m.group(2), 16) >> 6 & 1 and int(m.group(3), 16) >> 6 & 1
want(13, 'flag down after the clear', a, 581, 818); say(13, n == kept, 'SPUCNT and SPUSTAT bit 6 still 1 after the IRQ: %d of %d' % (kept, n))
# 14
g = collections.defaultdict(list)
for p in logs('spu-read-grid'):
    for nme, k, v in re.findall(r'^ +(\S.*?) +k= *(\d+) .*-> +([\d.]+)', rd(p), re.M): g[nme, int(k)].append(float(v))
    for l in re.findall(r'^.*(?:two|x2|TWO|pair).*$', rd(p), re.M)[:1]: g['two', 0].append(l)
print('      14 ', {k: med(v) for k, v in g.items() if k[1] in (0, 16, 17) and k[0] in ('SPUSTAT', 'SPUCNT', 'VOL0', 'STAT2')}, g.get(('two', 0), [''])[0])
# 16, 17, 21, 31
f16 = n16 = sw = nsw = 0; six = []; two = []; again = []; r31 = Counter = collections.Counter()
for p in logs('spu-curvol'):
    t = rd(p); m = re.search(r'^FIXED.*?\n(.*?)^SWEEP', t, re.M | re.S); prev = {}
    for l in m.group(1).split('\n'):
        z = re.match(r'^  ([0-9a-f]{4}): ([0-9a-f]{4}) ([0-9a-f]{4}) +([0-9a-f]{4}) ([0-9a-f]{4})', l)
        if not z: old = None; continue
        v, al, ar, bl, br = [int(x, 16) for x in z.groups()]; w = lambda x: (x << 1) & 0xFFFF
        n16 += 1; f16 += bl == w(v) and br == w(v ^ 0x7FFF) and (old is None or (al, ar) == old); old = (bl, br)
    for l in re.findall(r'^ voice \d .*:\n((?:  [0-9a-f ]+\n)+)', t[t.index('SWEEP'):t.index('VWRITE')], re.M):
        x = H(l); nsw += 1; sw += all(b - a_ == 0x38 for a_, b in zip(x, x[1:])) and x[0] == 0x38
    if re.search(DEAD, p) or not re.search(r'fired after \d+ cycles; SPUCNT', t): continue
    z = re.search(r'fired after (-?\d+) and (-?\d+) cycles', t); six.append(int(z.group(1))); two.append(int(z.group(2)))
    z = re.search(r'fired again after (-?\d+)', t); again.append(int(z.group(1)))
    z = re.search(r"voice 1's ring from 8 samples before the write:\n  (.*)\n  (.*)", t); r31[tuple(sorted(set(H(z.group(1) + ' ' + z.group(2)))))] += 1
say(16, f16 == n16, 'fixed volumes: %d of %d rows read the old pair at once, then the value times 2' % (f16, n16)); say(16, sw == nsw, 'sweep +0038h a sample: %d of %d' % (sw, nsw))
want(21, 'keyed off, block 6', six, 58878, 58890); want(21, 'block 2', [x for x in two if x != 699], 85178, 85241); say(21, two.count(699) == 1, 'one row of 699'); print('         again:', sorted(again)[:2], sorted(again)[-1], '(page 140,334 - 140,400 and one of 699)')
say(31, set(r31) == {(0xFF0, 0x1FDF)}, 'the ring round the ENVX write: %s' % {' '.join('%x' % x for x in k): v for k, v in r31.items()})
# 18, 37
K = [('3010h', 48, 64), ('3040h', None, 0), ('2300h', None, 0), ('set to 2000h', 152, 896), ('set to 2100h', 520, 528), ('both 2200h', 576, 768), ('set to 1000h', 200, 880), ('set to 1008h', 10886000, 10887000)]
q = collections.defaultdict(list); re37 = []; dis = []
for p in logs('spu-irq'):
    for l in rd(p).split('\n'):
        m = re.search(r'(no IRQ|IRQ after +(\d+))', l)
        if not m: continue
        for k, _, _ in K:
            if k in l: q[k].append(int(m.group(2) or -1)); break
        if 'reverb ENABLED' in l: re37.append(int(m.group(2) or -1))
        if 'reverb disabled' in l: dis.append(int(m.group(2) or -1))
for k, lo, hi in K:
    if lo is None: say(18, set(q[k]) == {-1}, '%s: no IRQ in %d' % (k, q[k].count(-1)))
    elif k.endswith('1008h'): x = [v for v in q[k] if v > 0]; say(18, True, '%s: %d - %d in %d, none in %d (page about 10,886,000, one none)' % (k, min(x), max(x), len(x), q[k].count(-1)))
    else:   # 24 and 32 cycles are the first look, with the flag of the row before still up (finding 55)
        want(18, k, [v for v in q[k] if v not in (24, 32)], lo, hi); st = sum(v in (24, 32) for v in q[k]); say(18, st == {'set to 2100h': 60, 'both 2200h': 3}.get(k, 0), '%s: %d read the old flag' % (k, st))
want(37, 'enabled', re37, 24808960, 24809920); say(37, sum(1 for x in dis if x < 1000) == 56 and sum(1 for x in dis if x >= 1000) == 6, 'disabled: %d read the old flag, a lap later %s' % (sum(1 for x in dis if x < 1000), sorted(x for x in dis if x >= 1000)[::5]))
# 50 and 47: the noise's moves and the attacks' steps in one run. Every tick is a multiple of g = 2^(14 - shift) of a count C; its number mod 8 says which steps use it
USE = {1: 0, 3: 0, 5: 0, 7: 0, 2: 1, 6: 2, 4: 3}   # tick number: the lowest step that moves the register on it
place = {}
for p in logs('spu-noisegrid'):
    R = [(k, int(a), int(b or 0), I(c), int(n)) for k, a, b, c, n in re.findall(r'^([TE]) (\d+)(?: (\d))? :([ \d]*) = (\d+)', rd(p), re.M)]
    def moves(k, a, b, c0):
        if k == 'E': return [i for i in range(1, 1024) if (i + c0) % 2 ** (a - 11) == 2 ** (a - 12)]
        g = 2 ** (14 - a) if a < 15 else None; o = []
        for i in range(1, 1024):
            C = i + c0; ks = [C // g % 8] if g and C % g == 0 else [] if g else [2 * C % 8, (2 * C + 1) % 8]
            if any(USE.get(x, 9) <= b for x in ks): o.append(i)
        return o
    for kind in 'TE':
        L = [r for r in R if r[0] == kind]
        if L: place[p, kind] = (len(L), [c0 for c0 in range(512) if all((lambda m: len(m) == n and m[:12] == c)(moves(k, a, b, c0)) for k, a, b, c, n in L)])
say(50, len(place) == 6 and all(len(v[1]) == 1 for v in place.values()) and all(place[p, 'T'][1][0] - place[p, 'E'][1][0] == 1 for p, k in place if k == 'E'), 'noise and envelopes on one count: %s' % sorted((unit(p), k) + (v[0], v[1]) for (p, k), v in place.items()))
# 73: the place of the IRQ against the expected write; -1 is a time, too
for p in logs('spu-capirqen-bc1ea6c4'):
    c = collections.Counter(int(x) for x in re.findall(r'^C \d+ -?\d+ -?\d+ (-?\d+)', rd(p), re.M)); m2 = [k for k, _ in c.most_common(2)]
    say(73, sorted(m2) in ([-1, 11], [-21, -11], [-22, -10]) and not any(1000 < abs(k) < 390000 for k in c), '%s: IRQ at %s in %s trials' % (unit(p), m2, [c[k] for k in m2]))
# 19, 22
q = collections.defaultdict(list); fl = 0
for p in logs('spu-lead-phase'):
    for l in rd(p).split('\n'):
        z = re.match(r'^(1000|2000) +(\d+) +[\d.]+ +\d+ +([\d.]+) +(\d+) +(-?[\d.]+)', l)
        if z and (int(z.group(2)) or z.group(1) == '2000'): q[z.group(1)].append(float(z.group(5)))
        elif z: fl += 1
want(19, 'pitch 1000h', q['1000'], 5.9, 6.1); want(19, 'pitch 2000h', q['2000'], 2.9, 3.1)
say(19, len(q['2000']) == 1080 and len(q['1000']) == 1035, 'rows %d and %d, left out %d' % (len(q['2000']), len(q['1000']), fl))
h1, h2, two = [], [], 0; other = []
for p in logs('spu-lead'):
    h = [int(x) for x in re.findall(r'^  hit \d+ at +(\d+)', rd(p), re.M)]
    if len(h) == 2 and '2 hits, then none' in rd(p): two += 1; h1.append(h[0]); h2.append(h[1] - h[0])
    else: other.append((unit(p), len(h)))
want(22, 'first hit', h1, 7463, 8304); want(22, 'second', h2, 2258, 2319); say(22, two == 52, '%d logs with two hits, others %s' % (two, other))
# 25
one = tw = 0; mn = collections.defaultdict(list)
for p in LOCK:
    try: j = json.loads(open(p, encoding='utf-8', errors='replace').read())
    except Exception: continue
    v = [x['spuRefresh'] for x in j.values() if isinstance(x, dict) and isinstance(x.get('spuRefresh'), (int, float))]
    mn[unit(p)] += v
    if len(v) < 2: continue
    tw += 1; one += any(all((x - s) % 256 <= 1 for x in v) for s in v)
print('      25 ', {u: (len(v), min(v), max(v)) for u, v in mn.items() if v})
say(25, tw - one == 39 and tw >= 997, '%d of %d sessions keep one place; low ends %d - %d, high ends %d - %d' % (one, tw, min(min(v) for v in mn.values() if len(v) > 1), max(min(v) for v in mn.values() if len(v) > 1), min(max(v) for v in mn.values() if len(v) > 1), max(max(v) for v in mn.values() if len(v) > 1)))
# 26, 27, 29, 30
on = []; en = []; kt = collections.defaultdict(list)
for p in logs('spu-konq'):
    t = rd(p); E = [I(l) for l in re.findall(r'^E (.*)$', t, re.M)]; base = E[0][1]; per = 393216 * 1.0
    e0 = [e for e in E if e[0] == 0][0]; e1 = [e for e in E if e[0] == 1][0]
    for a_, tw_, o in [I(l) for l in re.findall(r'^K (.*)$', t, re.M)]:
        x = min((((tw_ - e[1]) / 768 + (0 if e[0] == 0 else 256)) for e in (e0,)), key=abs); d = (o - x) % 512; on.append(d if d < 256 else d - 512)
for p in logs('spu-konenv'):
    for l in re.findall(r'^V (.*)$', rd(p), re.M): z = l.split(); en.append(int(z[2]) - int(z[1]))
want(26, 'samples from the write to the ring', on, 7.0, 9.0); want(26, 'ENVX first change', en, 3894, 5438)
A5, B5 = [], []; na = nb = 0
for p in logs('spu-kon-touch'):
    r = {int(a_): int(b) for a_, b in re.findall(r'^ +(\d+) +(\d+) +\d+$', rd(p), re.M)}; s = [d + v for d, v in r.items() if d >= 96 and d <= 736]
    if max(s) < 3300 and min(s) > 2700: na += 1; A5 += s
    else: nb += 1; B5 += s
want(27, 'one class (%d logs)' % na, A5, 2963, 3074); lo = [x for x in B5 if x < 3000]; hi = [x for x in B5 if x >= 3000]; want(27, 'the other (%d logs), early' % nb, lo, 2200, 2313); want(27, 'late', hi, 3750, 3828)
VOID = r'void-after|2026-10-05/spu-regs|2026-10-06/spu-regs'
T = collections.defaultdict(lambda: collections.defaultdict(list)); regs = logs('spu-regs')
for p in regs:
    sec = ''; t = rd(p)
    for l in t.split('\n'):
        z = re.match(r'^  (attack|decay to sustain|sustain|release)', l)
        if z: sec = z.group(1)[:3]
        z = re.match(r'^  (linear down|exponential down|linear|exponential|decay)? +(rate|shift) +(\w+) +(.*)$', l)
        if z and sec: 
            v = [int(x) if x != '-' else None for x in z.group(4).split()]
            for i, x in enumerate(v): T[sec, z.group(1), z.group(3)][i].append(x)
for key, i, lo, hi in ((('att', 'linear', '00'), 0, 5, 7), (('att', 'linear', '00'), 6, 7, 9), (('att', 'linear', '08'), 6, 14, 16), (('att', 'linear', '20'), 0, 41, 42), (('att', 'linear', '20'), 6, 590, 591), (('att', 'linear', '28'), 6, 2345, 2347), (('att', 'linear', '30'), 6, 9366, 9367), (('att', 'linear', '38'), 0, 2342, 2349), (('att', 'linear', '38'), 3, 18725, 18733),
    (('att', 'exponential', '20'), 4, 443, 444), (('att', 'exponential', '20'), 6, 1028, 1029), (('att', 'exponential', '28'), 4, 1760, 1760), (('att', 'exponential', '28'), 6, 4098, 4098), (('att', 'exponential', '30'), 4, 7026, 7027), (('att', 'exponential', '30'), 6, 16379, 16384),
    (('dec', 'decay', '4'), 4, 95, 97), (('dec', 'decay', '8'), 4, 1368, 1370), (('dec', 'decay', '12'), 4, 18174, 18176), (('sus', 'linear down', '20'), 2, 136, 138), (('sus', 'linear down', '20'), 3, 200, 202), (('sus', 'linear down', '20'), 5, 264, 266), (('sus', 'exponential down', '20'), 2, 355, 357), (('sus', 'exponential down', '20'), 3, 694, 696), (('sus', 'exponential down', '20'), 5, 2085, 2086),
    (('rel', 'linear', '8'), 5, 551, 552), (('rel', 'linear', '12'), 5, 8230, 8232), (('rel', 'exponential', '8'), 4, 1401, 1402), (('rel', 'exponential', '8'), 5, 2466, 2468)):
    want(29, ' '.join(key) + ' col %d' % i, [x for x in T[key][i] if x], lo, hi)
want(30, 'below 6000h', [x for x in T['rel', 'linear', '0'][0] if x], 40, 42); want(30, 'to 0', [x for x in T['rel', 'linear', '0'][5] if x], 42, 44)
# 38, 39
Z = [list(x) for x in zip(*json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tables.json')))['xa'])]
def shape(at):
    src = [15] * 90; src[at] = 28671; out = []
    for g_ in range(6, 90, 6):
        for j in range(7): out.append(sum((src[g_ - i] if g_ - i >= 0 else 15) * Z[i - 1][j] for i in range(1, 30)) >> 15)
    return out
SH = [shape(36 + i) for i in range(6)]; who = collections.defaultdict(list); pk = set(); w = []; n37 = []; n18 = []; nfit = 0
for p in logs('cd-xa'):
    for hz, vol, dv, cnt, peak, body in re.findall(r'^IMPULSE at (\S+) Hz \(LBA \d+\), CD input volume (\w+)h, drive volume (\w+)h.*?\n(?:  .*\n)*?  playback: .*?\((\d+) samples\); peak (-?\d+).*\n  round the peak.*\n((?: +[-\d ]+\n)+)', re.sub(r'\n\n(?=(?: +-?\d+){7})', '\n', re.sub(r'(LBA \d+\))((?:, CD input volume \w+h)?), cycles', lambda q_: q_.group(1) + (q_.group(2) or ', CD input volume 7fffh') + ', drive volume 80h, cycles', rd(p))), re.M):
        cnt = int(cnt); (n37 if hz == '37,800' else n18).append(cnt)
        if hz != '37,800' or dv != '80': continue
        v = I(body); m = 24; best = 9999
        if len(v) < 49 or v[24] < 20000: continue
        for s in SH:
            k = s.index(max(s))
            for sh in (-1, 0, 1):
                x = s[k + sh - 19:k + sh + 19]
                if len(x) == 38: best = min(best, max(abs(a_ - b) for a_, b in zip(v[24 - 19:24 + 19], x)))
        pk.add(v[24]); w.append(best); who[unit(p), v[24]].append(best); nfit += best <= 16
say(38, nfit == len(w) == 34 and {27152, 23204, 23199} <= pk, 'shapes within 16: %d of %d, worst %s, peaks %s' % (nfit, len(w), max(w or [0]), sorted(pk)))
print('         ', dict(who), 'odd counts', [x for x in n37 if not 4702 <= x <= 4707])
want(38, '37,800 Hz samples', [x for x in n37 if 4600 < x < 9000], 4702, 4707); want(38, '18,900 Hz', [x for x in n18 if x > 4000], 9406, 9407)
u37, u18, us, tail = [], [], [], []
for p in logs('cd-adpbusy'):
    for h, b in re.findall(r'^(18,900 Hz|37,800 Hz|STREAM).*\n((?:  .*\n)+)', rd(p), re.M):
        z = re.search(r'rise (\d+) p\d+, fall (\d+)', b)
        if not z: continue
        {'1': u18, '3': u37, 'S': us}[h[0]].append(int(z.group(2)) - int(z.group(1)))
        z = re.search(r'last fall (-?\d+)', b)
        if z: tail.append(-int(z.group(1)))
want(39, 'ADPBUSY 37,800', u37, 3612588, 3612753); want(39, '18,900', u18, 7225223, 7225393); want(39, 'the stream', us, 18063285, 18063417); want(39, 'fall before the last sample', tail, 10168, 11064)
# 41
rs = collections.defaultdict(list); sh = []; seen = []; big = []
for p in logs('spu-statx-tail'):
    cur = None
    for l in rd(p).split('\n'):
        z = re.match(r'^WRITE (\d+) halfwords.*200931E1h', l)
        if re.match(r'^\S', l): cur = int(z.group(1)) if z else None
        z = re.match(r'^  D +\d+ at.*rise7 \+(\d+) rise9 \+(\d+)', l)
        if z and cur: rs[cur].append(int(z.group(1))); assert z.group(1) == z.group(2)
        z = re.match(r'^ +(\d+) halfwords D +\d+: clear +\d+  bit 7 at +(-?\d+)  landed +(\d+) of', l)
        if z:
            nh, b7, ld = [int(x) for x in z.groups()]
            if nh == 128: big.append(ld)
            else: (sh if ld < 32 else seen).append((ld, b7))
want(41, 'rise, 32', rs[32], 1262, 1878); want(41, '64', rs[64], 1198, 1971); want(41, '128', rs[128], 1154, 2009)
say(41, len(sh) == 74 and len(seen) == 30 and set(big) == {128}, 'stopped early %d (landed %d - %d, bit 7 at %d or less), whole %d (bit 7 from %d on); 128: all of %d' % (len(sh), min(x[0] for x in sh), max(x[0] for x in sh), max(x[1] for x in sh), len(seen), min(x[1] for x in seen), len(big)))
# 51
q = collections.Counter(); late = []; hold = []
for p in logs('spu-noise'):
    t = rd(p); z = re.search(r'TWO: voices 1 and 3 differ at (\d+) of', t); q['two', z and z.group(1)] += 1
    z = re.search(r'ADPCM: ENDX (\d) env (\w+) flips (\d+)\n noise: ENDX (\d) env (\w+)', t); q['end', z and z.groups()[:2] + z.groups()[3:]] += 1
    z = re.findall(r'^ pitch \w+: flips (\d+)', t, re.M); q['pitch', len(set(z)) == 1] += 1
    r = [I(l.split('first')[0].split(':')[1]) + I(l.split('first')[1]) for l in re.findall(r'^ D +\d+: .*first.*$', t, re.M)]
    for x in r:
        for c_, i in ((x[0], x[2]), (x[1], x[3])): (hold if i == 0 else late).append(c_)
say(51, True, '%s; write taken in its sample up to %s, in the next from %s' % (dict(q), max(hold), min(late) if late else '-')); print('         ', min(hold), len(hold))
# 54, 55
V1 = collections.defaultdict(list); ir = collections.defaultdict(list)
for p in logs('spu-irqgap'):
    g = collections.defaultdict(list)
    for v, k, a_ in re.findall(r'^G (\d+) (\w) : \d+ (\d+) 1$', rd(p), re.M): g[int(v), k].append(int(a_))
    if not g: continue
    b = med(g[1, 'I'])
    for (v, k), x in g.items():
        for y in x: V1[k + ('' if 'irqgap-a' not in p else 'a'), v].append((y - b) % 768 if k == 'I' else (b - y) % 768)
print('      54  I', {v: (min(x), med(x), max(x)) for (k, v), x in sorted(V1.items()) if k == 'I'}); s = [y for (k, v), x in V1.items() if k == 'S' for y in x]; s2 = [y for (k, v), x in V1.items() if k == 'Sa' for y in x]; print('      55  the first build:', min(s2), max(s2), len(s2))
if s: want(55, "SPUSTAT's copy before voice 1", s, 34, 38)
def circ(v): return min(v, key=lambda c_: sum(min((c_ - x) % 768, (x - c_) % 768) for x in v))
def slots(t, pick):
    w_ = 0; z0 = []
    for p in logs(t):
        g = collections.defaultdict(list); 
        for v, x in pick(rd(p)): g[v].append(x)
        ref = circ(g[1]) if 1 in g else None
        if ref is None: continue
        for v, xs in g.items():
            for x in [circ(xs)]:
                d = (x - ref) % 768
                if v == 0: z0.append(d)
                elif v > 1 and ('envx' not in t or True): e = (x - ref - 24 * (v - 1) + 384) % 768 - 384; w_ = max(w_, abs(e))
    return w_, z0
def pi(t):
    for l in re.findall(r'^I (.*)$', t, re.M):
        a_ = I(l)
        if a_[4] > 0: yield a_[1], ((a_[4] + a_[5]) / 2 - a_[2]) % 768
def px(t):
    for l in re.findall(r'^X (\d+ \d+ \d+ .*)$', t, re.M):
        z = l.split()
        for y in z[4:]:
            lo, hi, _ = y.split(':'); yield int(z[1]), ((int(lo) + int(hi)) / 2 - int(z[2])) % 768
IS = slots('spu-irqslot-2e7763c1', pi); say(54, IS[0] <= 28, 'as said'); print('      54  irqslot worst %.1f, voice 0 at %s' % (slots('spu-irqslot-2e7763c1', pi)[0], sorted(set(round(x) for x in slots('spu-irqslot-2e7763c1', pi)[1]))[:1]), '(page: within 28; 552)')
a_ = slots('spu-envxslot-6f5c066c', px); print('      54  envxslot worst %.1f, voice 0 at %s' % (a_[0], [round(f(a_[1])) for f in (min, max)]), '(page: within 18; 736 - 760)')
st = collections.defaultdict(list)
for p in logs('spu-irqstat'):
    for l in re.findall(r'^S (.*)$', rd(p), re.M):
        z = I(l); st[z[0], z[1]].append(z[5] - z[3])
for v, lo, hi in ((0, 170, 206), (1, 716, 756), (23, 204, 242)): print('      55  voice %d: lo %d - %d' % (v, min(st[0, v]), max(st[0, v])), '(page %d - %d)' % (lo, hi))
up = n = 0; far = 0
for p in logs('spu-irqstale'):
    for l in re.findall(r'^R (.*)$', rd(p), re.M):
        z = I(l); n += 1
        if 0 < z[4] < z[3]: up += 1; far = max(far, z[1] - z[0])
print('      55  up at the arming: %d of %d, the latest %d after the acknowledge (page 284 of 3,600, 740)' % (up, n, far))
# 58
q = collections.defaultdict(set); lay = collections.Counter()
for p in logs('spu-fillhold'):
    for v, n_, ch in re.findall(r'^F \d+ (\w+) (\d+) : changed (\d+)', rd(p), re.M):
        if v == '0000': q[unit(p)].add((int(n_), int(ch)))
for p in logs('spu-fillhold6'):
    for v, r in re.findall(r'^P (\w+) : (.*)$', rd(p), re.M):
        for a_, s, x in re.findall(r'(\w+)\+\w+/(\d+)=(\w+)', r): lay[v, x, int(a_, 16) * 2 >> (12 if v == '0000' else 11), s] += 1
say(58, all(c_ == n_ for u in ('1000', '1001') for n_, c_ in q[u]) and all(c_ == 0 for u in q if u not in ('1000', '1001') for n_, c_ in q[u]), str({u: sorted(v) for u, v in q.items()})); print('         layout (value, sound, address / 1000h or 800h, step):', dict(lay))
# 65
ok = n = off = noff = 0
for p in logs('spu-cdmix'):
    t = rd(p); cfg = {}; Lr = {}; ar = collections.defaultdict(list)
    for l in t.split('\n'):
        z = l.split()
        if len(z) < 3: continue
        if z[0] == 'C' and z[1].isdigit(): cfg[z[1]] = z
        if z[0] in 'LR' and len(z) > 9 and z[2] == ':': Lr[z[0], z[1]] = [s16(int(x, 16)) for x in z[3:]]
        if z[0] == 'A': ar[z[1]] += [s16(int(x, 16)) for x in z[4:]]
    for k, z in cfg.items():
        if not ar[k]: continue
        c_ = int(z[4], 16)
        if not (c_ & 1 and c_ & 4): off += sum(1 for x in ar[k] if x); noff += len(ar[k])
say(65, off == 0, 'bit 0 or 2 clear: %d of %d work-area values not 0 (the 7,560 fits: recheck15.py)' % (off, noff))
# 69
def blocks(t):
    q = collections.defaultdict(list); f_ = collections.defaultdict(list)
    for p in logs(t):
        mode = None
        for l in rd(p).split('\n'):
            z = l.split()
            if z and z[0] == 'R': mode = (z[2], z[3])
            if z and z[0] == 'B' and mode:
                e = [int(x.split(':')[0]) for x in z[2:]]; f_[mode].append(e[0])
                if len(e) > 9: q[mode].append((e[-1] - e[4]) / (len(e) - 5))
    return q, f_
for t in ('spu-readtime-c891b5e5', 'spu-writetime-7736fb78'):
    q, f_ = blocks(t); print('      69 ', t[4:9], {k: (round(min(v)), round(max(v))) for k, v in sorted(q.items())}, 'first', {k: (min(v), max(v)) for k, v in f_.items() if k[1] == '16'})
# 70
def gauss(): return json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tables.json')))['gauss']
G = gauss(); FA = (0, 60, 115, 98, 122); FB = (0, 0, -52, -55, -60)
def dec(nib, hd, h):
    out = []; sh = hd & 15; f = hd >> 4
    for x in nib:
        s = s16(x << 12); s = (s >> sh) if sh < 13 else (-128 if s < 0 else 0)
        if f < 5: s += (((h[0] * FA[f]) >> 5) + ((h[1] * FB[f]) >> 5)) >> 1
        s = max(-32768, min(32767, s)); out.append(s); h[1] = h[0]; h[0] = s
    return out
end = collections.defaultdict(set); n = good = 0
for p in logs('spu-oddstart'):
    rows = rd(p).split('\n')
    for l in rows:
        if re.search(' pm', l): continue
        z = l.split()
        if l[:2] == 'E ' and z[2] == '1000' and z[7] == ':': end[z[1], z[3]].add(int(z[9]))
        if l[:2] == 'S ' and z[2] == '1000' and z[7] == ':' and z[9] == ':' and int(z[8]) >= 0:
            f0, b9, h0, b8 = [int(x, 16) for x in z[3:7]]; h = [0, 0]
            nb = lambda k, a_, b: [k if a_ <= i < b else 0 for i in range(28)]
            one_ = [1] * 12 + [b8 & 15, b8 >> 4, b9 & 15, b9 >> 4] + [3] * 12
            if z[1] == '200': s = dec(one_, h0, h)
            elif z[1] == '201': s = dec(one_[16:20], b8, h) + dec(one_[20:], h0, h)
            else: continue
            if f0 & 1: s += []
            else:
                s += dec([4] * 28, 0, h) + dec([5] * 28, 0, h)
            s = [0, 0, 0] + s; L_ = len(s); s += [0] * 80; ev_ = [0x3800, 0x7000, 0x7FFF, 0x3FFF, 0x77FF] + [0x7FFF] * 200; v = []
            for i in range(80):
                k = i; a_ = (G[255] * s[k] >> 15) + (G[511] * s[k + 1] >> 15) + (G[256] * s[k + 2] >> 15) + (G[0] * s[k + 3] >> 15); v.append(a_)
            got = [int(x, 16) for x in z[10:]]; n += 1
            # the ring starts at its first sample that is not 0; the envelope's first two steps scale the start
            hit = False; stop = L_ - 3 - 13                                  # the last block of an end is heard up to its sample 16
            for sh in range(0, 6):
                for eo in range(-3, 6):
                    m = [(v[i + sh] * (ev_[i + eo] if i + eo >= 0 else 0) >> 15) >> 8 & 255 for i in range(48)]; lim = min(48, max(6, stop - sh - 6))
                    if m[:lim] == got[:lim]: hit = True
            good += hit
say(70, end['200', '00'] == {78} and end['201', '00'] == {62} and end['200', '01'] == {22} and end['201', '01'] == {6}, 'ENDX %s' % {k: sorted(v) for k, v in end.items() if k[0] in ('200', '201')}); say(70, good >= n - 8, 'rows as the text says, but for eight with a history'); print('      70  rows at 1000h from 200h / 201h that fit: %d of %d' % (good, n))

# ---- added after the random draws and the two fresh readers (2026-12-25)
med0 = lambda v: sorted(v)[len(v) // 2]
# 69 and 10: the first block of a write, 4 cycles a word (8 at 220931E1h), and what is left over is the test's own code
f = collections.defaultdict(list)
for p in logs('spu-writetime-7736fb78'):
    for c, b, d in re.findall(r'^R \d+ (\w) (\d+) .*\nB \d+ (\d+):', rd(p), re.M): f[c, int(b)].append(int(d))
say(69, all(med0(f[c, b]) == 57 + k * b for c, k in (('U', 4), ('S', 8)) for b in (4, 8, 16)), 'first block of a write: %s' % {k: med0(v) for k, v in sorted(f.items())}); say(10, (86, 150) == (22 + 4 * 16, 22 + 8 * 16), '86 and 150 are 22 + 16 words at 4 and 8')
# 9: blocks of 17 words at 200931E1h: ffff, the 32, the last once more
good = n = 0
for p in logs('spu-dma'):
    for body in re.findall(r'^  BIOS \w+, block 17, run \d:\n((?:    .*\n)+)', rd(p), re.M):
        v = H(body)
        for b in (0, 34):
            w = v[b:b + 34]; n += 1; good += w[0] == 0xFFFF and all(x in (y, 0xFFFF) for x, y in zip(w[1:], [0x1000 + b // 34 * 32 + min(31, i) for i in range(33)]))
say(9, (good, n) == (304, 306), '17 words at the BIOS value: %d of %d blocks lose nothing, two have an odd halfword (d7ff, f7fb)' % (good, n))
# 5, 12: both runs of every row
b8 = collections.defaultdict(list); d0 = []
for p in logs('spu-busy'):
    s = ''
    for l in rd(p).split('\n'):
        z = re.match('(LENGTH|PHASE|WAIT)', l); s = z.group(1) if z else s
        r = [tuple(map(int, x)) for x in re.findall(r'(\d+) ([01]) +(\d+)', re.sub(r'^ +(N= *\d+)?( D= *\d+)?(W= *\d+)?', '', l))] if re.match(r' +[NW]=', l) else []
        z = re.match(r' +N= *(\d+)(?: D= *(\d+))?', l)
        if s != 'PHASE' or z and z.group(2) == '0': d0 += [x[0] for x in r]
        if s == 'PHASE' and z and z.group(1) == '8': b8[int(z.group(2))] += [x[1] for x in r]
want(12, 'D = 0 in all three parts', d0, 600, 737)
say(5, (sum(b8[288]), len(b8[288])) == (86, 94) and all(not sum(b8[d]) for d in (0, 96, 192, 672)) and all(all(b8[d]) for d in (384, 480, 576)), 'eight halfwords seen busy: %s' % {d: '%d/%d' % (sum(v), len(v)) for d, v in sorted(b8.items())})
# 14: whole passes
g = collections.defaultdict(list)
for p in logs('spu-read-grid'):
    for k, v in re.findall(r'^  SPUSTAT +k= *(\d+) +(\d+) -', rd(p), re.M): g[int(k)].append(int(v) / 256)
    g['two'] += [int(v) / 256 for v in re.findall(r'^  STAT2 +k= *0 +(\d+) -', rd(p), re.M)]
say(14, [round(med0(g[k])) for k in (0, 16, 17, 31, 'two')] == [22, 22, 23, 37, 43], 'a pass with 0, 16, 17, 31 no-ops, and two reads: %s' % ['%.2f' % med0(g[k]) for k in (0, 16, 17, 31, 'two')])
# 25: the sessions with more than one place
near = lambda a, b: min((a - b) % 256, (b - a) % 256); kinds = collections.Counter()
for p in LOCK:
    v = [x['spuRefresh'] for x in json.load(open(p)).values() if isinstance(x, dict) and isinstance(x.get('spuRefresh'), int)]
    far = max([near(a, b) for a in set(v) for b in set(v)] or [0])
    if len(v) < 2 or far < 2: continue
    odd = [i for i, x in enumerate(v) if near(x, v[0]) > 1]
    kinds['one off by 5'] += all(near(v[i], v[0]) == 5 and near(v[i - 1], v[0]) < 2 and i + 1 < len(v) and near(v[i + 1], v[0]) < 2 for i in odd); kinds['all'] += 1
    kinds['3 to 7'] += far <= 7
say(25, (kinds['all'], kinds['one off by 5'], kinds['3 to 7'] - kinds['one off by 5']) == (39, 10, 3), 'sessions with more places: %s' % dict(kinds))
# 33: the programs after spu-curvol, no voice gets past its first header
V = [p for p in sum(F.values(), []) if DEAD in p]; T = ''.join(rd(p) for p in V if 'spu-lead-' in p or 'spu-regs' in p or 'spu-reverb-S' in p)
say(33, 'ENDX 000000' in T and '(control): level 0000, 1F801C0Eh 0202' in T and T.count('repeat address 0000, envelope 7fff, ENDX bit 0 0') == 1 and all(re.search(r'1000h +\d+ cycles\n +1008h +no IRQ', rd(p)) for p in V if 'decode-ahead' in p), 'the dead programs of 2026-10-08: ENDX 0, no loop start, first header only')
# 72, 56, 61, 22
q = collections.defaultdict(lambda: [0, 0]); lat = []
for p in logs('spu-irqlat'):
    for k, n, i in re.findall(r'^L (\d) (\d+) \d+ (\d)', rd(p), re.M): q[k, int(n)][0] += int(i); q[k, int(n)][1] += 1
for p in logs('spu-irqstat'): lat += [int(h) - int(te) for te, h in re.findall(r'^S [345] \d+ (\d+) \d+ (\d+) ', rd(p), re.M) if int(h)]
say(72, min(n for (k, n), v in q.items() if k == '5' and v[0]) == 8 and min(n for (k, n), v in q.items() if k in '34' and v[0]) == 7 and max(lat) == 249, 'first at 8 no-ops (transfer address), 7 (the others); the longest of %d waits %d cycles' % (len(lat), max(lat)))
w = [int(h) - int(te) for p in logs('spu-irqarm2') for te, h in re.findall(r'^Q \d \d \d+ (\d+) \d+ (\d+)', rd(p), re.M) if int(h)]; want(56, 'at once, second test', w, 21, 781)
k = [re.findall(r'^K \d+ (-?\d+)', rd(p), re.M) for p in sum((v for k2, v in F.items() if k2.startswith('spu-bootprobe')), [])]; say(61, len(k) == 152 and sum(set(x) == {'-1'} for x in k) == 2, '%d logs, %d with no sound in the ring' % (len(k), sum(set(x) == {'-1'} for x in k)))
h = [[int(x) for x in re.findall(r'^  hit \d+ at +(\d+)', rd(p), re.M)] for p in logs('spu-lead')]; h = [x for x in h if len(x) > 2]; say(22, len(h) == 1 and round((h[0][2] - h[0][0]) / 21504, 1) == 586, 'the log with %d hits: %d cycles a round, %.2f blocks' % (len(h[0]), h[0][2] - h[0][0], (h[0][2] - h[0][0]) / 21504))
# after the sixth reader: 59, 39, 46, 69, 41, 50, 60, 36, 62
a = [re.findall(r'^F \d (\d+) (\d)', rd(p), re.M) for p in logs('spu-capfrac')]; say(59, sum(map(len, a)) == 165 and sum(k != '0' for x in a for k, _ in x) == 160, '%d looks, %d after a hold' % (sum(map(len, a)), sum(k != '0' for x in a for k, _ in x)))
a = [re.search(r'^D (\d+)', rd(p), re.M).group(1) for p in logs('spu-capfrac2')]; say(59, a == ['0'] * 11, 'IRQs while Rep8 is held, by log: ' + ' '.join(a))
a = {unit(p): I(' '.join(re.findall(r'^Z (\d+) \d', rd(p), re.M)))[-1] for p in logs('spu-capfrac')}; say(59, a.pop('1000') == 8 and set(a.values()) == {3, 4}, 'Rep8 samples at the end: 1000 8, others ' + str(a))
r = []
for p in logs('cd-adpbusy'):
    for up, irq in re.findall(r'^    rise (\d+) p\d+, fall \d+ p\d+\n  interrupts:(.*)', rd(p).split('\nSTREAM')[0], re.M):
        if len(re.findall('INT1', irq)) > 2: r.append(min(int(x) for x in re.findall(r'INT1 (\d+)', irq) if int(x) > int(up)) - int(up))
n39 = [x for x in r if x > 100000]; want(39, 'ADPBUSY up before the INT1', n39, 107627, 136806)
want(46, 'silent voices', [rd(p).count(' 811c9dc5') for p in logs('fuzz-spu', r'spud|11-01-spu2')], 344, 371)
for t, exp in (('spu-readtime-c891b5e5', {16: (949, 1412), 8: (374, 731), 4: (177, 473)}), ('spu-writetime-7736fb78', {16: (931, 1425), 8: (359, 729), 4: (176, 459)})):
    st = collections.defaultdict(list); lng, soon, late = [], [], []
    for p in logs(t):
        for m, bs, M, C, g in re.findall(r'^R \d+ (\w) (\d+) \d+ (\d+) \d+ (\d+) \d+ \d+\nB \d+ (.*)', rd(p), re.M):
            d = [int(x.split(':')[0]) for x in g.split()]; st[int(bs)] += [y - x for x, y in zip(d[4:], d[5:])]
            if m + bs == 'U16': (lng if int(C) - int(M) >= 1200 else soon).append(d[0])
            if m + bs == 'U16' and d[0] > 155: late.append(int(C) - int(M))
    for bs in exp: want(69, t[:12] + ' steps of %d words' % bs, st[bs], *exp[bs])
    if 'read' in t: want(69, 'first block, late start', lng, 115, 155); say(69, max(soon) == 696 and len(soon) == 43 and max(late) == 1086, 'first block, early start: up to %d in %d trials; the last long wait at %d' % (max(soon), len(soon), max(late)))
a = [x for p in logs('spu-statx-tail') for x in I(' '.join(re.findall(r'rise7 \+?(\d+)', re.search(r'^DELAY.*?(?=^MANUAL)', rd(p), re.M | re.S).group(0))))]; want(41, 'bit 7 at 220931E1h', a, 1218, 1953)
a = [(int(s), 2 * (int(y) - int(x))) for p in logs('spu-noise') for s, l in re.findall(r'^ shift ([123]): (.*)', rd(p), re.M) for x, y in zip(l.split(), l.split()[1:])]; say(50, set(a) == {(s, 2 << (14 - s)) for s in (1, 2, 3)}, 'slow clocks: ' + str(sorted(set(a))))
up = dn = one = fit = late = 0; off = []; first = []; last = []
for t in ('4f48f687', '52d9bfa4', 'aad50583'):
    for p in logs('spu-readstart-' + t):
        for E, M, S, C, st in re.findall(r'^R \d+ \w \w (\d+) (\d+) (\d+) (\d+) (\w{4}) ', rd(p), re.M):
            E, M, S, C, st = int(E), int(M), int(S), int(C), int(st, 16) >> 7 & 3; up += st == 3; dn += st == 0; one += st in (1, 2)
            (first if st == 3 else last).append(C - M); late += st == 0 and C - S >= 800
            u = E
            while u + 768 <= C - 8: u += 768
            if (u - M >= 1148) == (st == 3): fit += 1
            else: off.append(min(C - 8 - u, u + 768 - C + 8))
say(11, (up, dn, one, fit, late, len(off), max(off), min(first), max(last)) == (631, 5849, 0, 6444, 244, 36, 29, 1228, 1566), 'bits 8 and 7 on a read: up %d, down %d, one alone %d, the rule fits %d, late looks still down %d, farthest miss %d, %d and %d' % (up, dn, one, fit, late, max(off), min(first), max(last)))
a = {}
for p in logs('spu-dmaread3'):
    c = collections.Counter()
    for w, s in re.findall(r'^D 0 (\d+) \d : (.*)$', rd(p), re.M):
        n = 2 * int(w); s = s.split(); at = 0
        for b in range(0, len(s), n):
            c.update(x for i, x in enumerate(s[b:b + n]) if x != ('--' if i == 0 else '%02x' % ((at + min(31, i - 1)) & 255))); at += min(n, 32)
    a[unit(p) + (' ' + p.split('-spudmaread3-')[1][:2] if '-spudmaread3-' in p else '')] = c
say(68, len(a) == 13 and sum(a['1000'].values()) == 10 and sum(a['1000 r2'].values()) == 12 and a['1000 r2']['--'] == 1 and sum(a['9001'].values()) == 48 and a['9001']['--'] == 17 and a['9001']['b309'] == 21, 'strays with 0, of them FFFFh: ' + ', '.join('%s %d/%d' % (u, c['--'], sum(c.values())) for u, c in a.items()))
LO, HI = [], []
for p in logs('spu-konq'):
    K = collections.defaultdict(list)
    for n, tw, i in re.findall(r'^K (\d) (\d+) (\d+)', rd(p), re.M): K[int(n)].append(int(tw) - 768 * int(i))
    ref = K[0][0]; B = {n: [(x - ref + 98304) % 196608 - 98304 for x in v] for n, v in K.items()}
    for x in B:
        for y in B:
            if y > x: LO.append((max(B[x]) - min(B[y]) - 1536) / (y - x)); HI.append((min(B[x]) + 1536 - max(B[y])) / (y - x))
say(60, abs(max(LO) - 7.5) < .06 and abs(min(HI) - 8.25) < .06, 'cycles a store that all logs allow: %.2f to %.2f' % (max(LO), min(HI)))
miss = []
for p in logs('spu-latch', DEAD):
    k = [I(l) for l in re.findall(r'^  D +\d+: +(\d+ +\d+ +onset +\d+ +\d+)', rd(p), re.M)]; r = [I(l) for l in re.findall(r'^  D +\d+: +(\d+ +\d+ +-?\d+ +-?\d+ +-?\d+ +-?\d+ +-?\d+ +-?\d+ +-?\d+ +-?\d+) *$', rd(p), re.M)]
    if not k or k[0][2] != 8: continue
    def border(q): v = sorted({x[1] for x in q}); return max(x[0] for x in q if x[1] == v[0]), min(x[0] for x in q if x[1] == v[-1])
    a, b = border([x for w in k for x in ((w[0], w[2]), (w[1], w[3]))]); c, d = border([x for w in r for x in ((w[0], w[2]), (w[1], w[6]))])
    miss.append(max(0, max(759 - b, 633 - d) - min(764 - a, 640 - c)))
say(36, len(miss) == 23 and max(miss) == 2, '%d class A logs, one lateness each fits to %d cycles' % (len(miss), max(miss)))
print('to look at:', bad)
