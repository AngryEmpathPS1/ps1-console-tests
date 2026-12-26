"""A third reader, for the findings recheck15.py leaves out. It shares no code with build.js, calc.js, tests.js or recheck15.py.
The numbers after `page` are typed from gpu.md; the script works them out again from the logs.   python recheck28.py [checkout]
It also looks for: rows that say something else (minority), numbers that are the best of a few tries, and logs a finding doesn't use."""
import os, re, sys, glob
from fractions import Fraction as Fr
from statistics import median
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
ALL = [p.replace('\\', '/') for p in glob.glob(ROOT + '/consoles/**/*.txt', recursive=True)]
BAD = re.compile('SCPH-5501/2026-11-01-gp1/|slowvram|2026-11-01-wh|l00-slow|FROZEN')
def files(test): return sorted(p for p in ALL if re.fullmatch(re.escape(test) + r'(-again)?(-(SCPH-\d+|runner|unirom).*)?\.txt', p.rsplit('/', 1)[1]) and not BAD.search(p))
def text(p):
    b = open(p, 'rb').read(); return (b.decode('utf-16') if b[:2] == b'\xff\xfe' else b.decode('latin-1')).replace('\r', '')
def is_old(p): m = p.split('/consoles/')[1].split('/')[0]; return m in ('SCPH-1000', 'SCPH-1001') and 'unit-2' not in p
def model(p): return p.split('/consoles/')[1].split('/')[0][5:]
def split(test):
    f = files(test); return [(text(p), p) for p in f if not is_old(p)], [(text(p), p) for p in f if is_old(p)]
bad = 0
def say(n, ok, what):
    global bad; bad += not ok; print(('ok   ' if ok else 'LOOK ') + str(n).rjust(3) + '  ' + what)
def rng(v, d=0): f = lambda x: ('%.' + str(d) + 'f') % x; return f(min(v)) + ('' if f(min(v)) == f(max(v)) else ' - ' + f(max(v)))
def near(a, b, tol=0.51): return abs(a - b) <= tol

# 10: first k at which a bit reads 1, and how long it can read 0 again after that
def f10():
    # k whose probe function runs from RAM each time (gpu/cold.js lists them from the program file) are left out
    KS = list(range(48)) + list(range(48, 241, 8))
    want = {'GP0(02h)': (13, 120, 144, '31 72 136 184 224'), 'GP0(60h)': (13, 192, 241, '18 32 42 64 112 136 168 184 208 224'), 'GP0(68h)': (13, 26, 21, '20 45 120 176 216'), 'GP0(64h)': (12, None, None, '7 36 88 152 192 232'), 'GP0(40h)': (21, 56, 44, '104 136 160 184 208 224 240'), 'GP0(20h)': (31, 96, 96, '13 14 40 88 120 152 176 192 216 232')}
    n, o = split('gpu-cmd-ready'); ok = True; tex = set()
    for era, S in ((1, n), (2, o)):
        got = {k: [] for k in want}
        for t, p in S:
            for k, w in want.items():
                m = re.search(re.escape(k) + r'.*:\n\s+26: ([01 ]+)\n\s+28: ([01 ]+)\n', t); cold = set(map(int, w[3].split()))
                b = [next((q for q, c in zip(KS, m[g].replace(' ', '')) if c == '1' and q not in cold), 241) for g in (1, 2)]
                ok &= b[1] == w[0]; got[k].append(b[0])
                if k == 'GP0(64h)': tex.add((era, b[0]))
        for k, w in want.items(): ok &= w[era] is None or median(got[k]) == w[era]
    say(10, ok, '%d logs; textured rectangle, bit 26 (1 new, 2 old): %s' % (len(n) + len(o), sorted(tex)))
# 12
def f12():
    n, o = split('gpu-a0-ready'); ok = True; d = set()
    for S, w in ((n, 16), (o, 11)):
        for t, p in S:
            A = t.split('SHORT')[1]; R = {}
            for m in re.finditer(r'k=\s*(\d+)\s+GPUSTAT \w+\s+26/27/28 ([01]{3})', A):
                if int(m[1]) in R: break
                R[int(m[1])] = m[2]
            f28 = min(k for k in R if R[k][2] == '1'); f26 = min(k for k in R if R[k][0] == '1'); d.add((f28, f26, 'old' if w == 11 else 'new')); ok &= (f28, f26) == (6, w) and all(R[k] == '000' for k in range(6))
    say(12, ok, '%d logs, first k of bits 28 and 26: %s' % (len(n) + len(o), sorted(d)))
# 13
def f13():
    n, o = split('gpu-c0-size'); ok = True; L = []; KS = list(range(40)) + list(range(44, 129, 4)); cold = {32, 33, 34, 35, 80, 84, 116, 120}
    for c, a, b in (('2x1', (20, 22), (16, 16)), ('4x1', (21, 22), (18, 18)), ('8x1', (23, 23), (22, 22)), ('16x1', (27, 27), (30, 31)), ('32x1', (36, 37), (48, 48)), ('64x1', (39, 39), (52, 52)), ('1024x512', (39, 44), (52, 52)), ('2x2', (25, 25), (24, 24))):
        for S, w in ((n, a), (o, b)):
            v = [next(q for q, x in zip(KS, re.search(r'^\s*' + c + r'\s+x=0\s+first\s+\d+\s+([01]+)', t, re.M)[1]) if x == '1' and q not in cold) for t, p in S]; ok &= (min(v), max(v)) == w; L.append(c + ' ' + rng(v))
    say(13, ok, '%d logs; %s' % (len(n + o), ', '.join(L)))
# 14
def f14():
    n, o = split('gpu-c0-ready'); R = [re.findall(r'^k=\s*\d+\s+GPUSTAT (\w+)\s+bit 27 (\d)\s+after the read (\d)', t, re.M) for t, p in n + o]
    all1 = sum(a[1] == '1' for r in R for a in r); tot = sum(len(r) for r in R); busy = sum((int(a[0], 16) >> 26 & 5) == 0 for r in R for a in r); aft = sum(a[2] == '1' for r in R for a in r)
    say(14, all1 == tot, '%d probes: bit 27 set at the probe in %d, bits 26 and 28 clear in %d, bit 27 still set after the read in %d' % (tot, all1, busy, aft))
# 15
def f15():
    n, o = split('gpuinfo-latch'); ok = True; W = {}
    for t, p in n + o:
        S = dict()
        for sec, body in re.findall(r'\n  ([A-F])\b[^\n]*\n((?:    .*\n?)+)', t): S[sec] = re.findall(r'(VRAM read|GP1\(10h\)) ?(\w+)?.*?([0-9a-f]{8})\s*$', body, re.M)
        for s in S:
            v = None
            for a in S[s]:
                new = int(a[2], 16)
                if a[0] == 'GP1(10h)' and v is not None:
                    i = int(a[1][:-1], 16); m = {2: 0xFFFFF, 3: 0xFFFFF, 4: 0xFFFFF, 5: 0x3FFFFF, 7: 0xFFFFFFFF, 8: 0xFFFFFFFF}.get(i, 0)
                    if is_old(p) and i in (7, 8): m = 0
                    if (new & ~m) != (v & ~m & 0xFFFFFFFF): ok = False; W[(s, i, is_old(p))] = (hex(v), hex(new))
                    if i in (7, 8) and m and new != {7: 2, 8: 0}[i]: ok = False
                v = new
    say(15, ok, '%d logs %s' % (len(n + o), W or ''))
# 88, 87
def f88():
    n, o = split('gpu-info1'); ok = True; c = 0; sets = {}
    for t, p in n + o:
        for a, b in re.findall(r'^DM (\w\w) stat=(\w{8})', t, re.M):
            a = int(a, 16); b = int(b, 16); c += 1; ok &= (b >> 17 & 63) == (a & 63) and (b >> 16 & 1) == (a >> 6 & 1) and (b >> 14 & 1) == (0 if is_old(p) else a >> 7 & 1)
        for r, a, b in re.findall(r'^INFO (E\d) (\w+) -> (\w+)', t, re.M): k = (r, is_old(p)); sets[k] = sets.get(k, 0) | int(b, 16); w = {'E2': 20, 'E3': 19 if is_old(p) else 20, 'E4': 19 if is_old(p) else 20, 'E5': 22}[r]; ok &= int(b, 16) == int(a, 16) & (1 << w) - 1
    say(88, ok, '%d values; bits kept %s' % (c, {k[0] + (' old' if k[1] else ''): v.bit_length() for k, v in sorted(sets.items())}))
def f87():
    n, o = split('gpu-gp1scan'); ok = True; hi = lo = 0; oth = 0
    for t, p in n + o:
        base = int(re.search(r'^B (\d+)', t, re.M)[1])
        for c, a, d, s in re.findall(r'^G (\w+) (\w+) (\d+) (\w+)', t, re.M):
            stop = int(d) > 5000
            if stop: ok &= int(c, 16) == 11 and int(a, 16) >= 0x20F and not is_old(p) and int(s, 16) & ~0x80000000 == 0x802000 or False; hi += 1
            elif int(c, 16) == 11 and not is_old(p): ok &= int(a, 16) <= 0x1FE; lo += 1
            elif int(d) > base + 100: oth += 1
    r = [re.findall(r'^S (\d) \w+ (\d)', t, re.M) for t, p in split('gpu-revive')[0]]; dead = {tuple(i for i, k in x if k == '0') for x in r}
    say(87, ok and dead == {('6',), ('0', '6')}, '%d stops, %d values that did nothing, %d other commands far over the base; revive: not ready only at step %s' % (hi, lo, oth, dead))
# 16
def f16():
    n, o = split('gpu-abort'); ok = True; W = {('FILL', 1024): ((11136, 12864), (11424, 11424)), ('FILL', 4096): ((45808, 49760), (44800, 44800)), ('RECT', 4096): ((7612, 7770), (7674, 7682)), ('RECT', 16384): ((30526, 32186), (30692, 30758)), ('TRI', 4096): ((7578, 7999), (7622, 7642)), ('GTRI', 4096): ((3854, 3890), (3755, 3765))}; L = []
    for (k, N), w in W.items():
        for S, r in ((n, w[0]), (o, w[1])):
            v = [int(re.search(r'^\s*' + k + r'\s+N\s+' + str(N) + r' \| px\s+(\d+)', t, re.M)[1]) for t, p in S]; ok &= (min(v), max(v)) == r
    rd = []
    for t, p in n: rd += [int(a) for px, s, a in re.findall(r'\| px\s+(\d+).*after reset (\d{3}), ready \+(\d+)', t) if s[0] == '0']
    say(16, ok and min(rd) == 16 and max(rd) == 128, '%d logs; bit 26 back after a cut %d to %d' % (len(n + o), min(rd), max(rd)))
# tables "label  number ..." taken as they are
def table(n, test, rows, era=None, tol=0.51, agg=median, pre=''):
    N, O = split(test); ok = True; c = 0; far = []
    for k, col, wn, wo in rows:
        for S, w in ((N, wn), (O, wo)):
            if w is None: continue
            v = []
            for t, p in S:
                m = re.search(pre + re.escape(k) + r'\s+(.*)$', t, re.M)
                if m: v.append(float(re.findall(r'-?\d+(?:\.\d+)?', re.sub(r'\.\.', ' ', m[1]))[col]))
            if not v: ok = False; far.append(k + ' no data'); continue
            c += len(v)
            if isinstance(w, tuple): good = near(min(v), w[0], tol) and near(max(v), w[1], tol)
            else: good = near(agg(v), w, tol)
            if not good: ok = False; far.append('%s page %s logs %s' % (k, w, rng(v, 1)))
    say(n, ok, '%s: %d readings %s' % (test, c, '; '.join(far)))
# 20, 55: the slope per primitive in a list
def slope(n, test, rows, a, b, ia, ib):
    N, O = split(test); ok = True; far = []
    for k, wn, wo in rows:
        for S, w in ((N, wn), (O, wo)):
            v = []
            for t, p in S: m = re.search(r'^' + re.escape(k) + r'\s+((?:\d+\s+)+\d*)', t, re.M); q = [int(x) for x in m[1].split()]; v.append((q[ib] - q[ia]) / (b - a))
            if not near(median(v), w, 0.06) : ok = False; far.append('%s page %s logs %s' % (k, w, rng(v, 2)))
    say(n, ok, '%s, %d logs %s' % (test, len(N + O), '; '.join(far)))
# 24, 27: gpu-shape-time17
def f27():
    n, o = split('gpu-shape-time17'); ok = True; far = []
    for k, bn, x, bo, y in (('flat 128', 4415, (6.1, 6.3), 4976, (.2, .3)), ('gour 128', 8685, (1.0, 1.2), 9350, (.1, .1)), ('semi 128', 6709, (9.7, 9.8), 13462, (.1, .1)), ('semi gour 128', 8745, (6.6, 6.7), 26192, (0, 0)), ('tex 128', 27500, (7.8, 7.9), 36410, (0, 0)), ('tex4 128', 12805, (5.2, 5.5), 14894, (0, 0)), ('gtex 128', 27616, (7.7, 7.9), 36532, (0, 0)), ('tex 64 min', 19598, (8.5, 8.6), 29410, (0, 0)), ('flat 256x64', 4345, (6.1, 6.3), 4658, (.1, .1)), ('gour 256x64', 8621, (.9, 1.1), 9031, (.1, .1))):
        for S, b, w in ((n, bn, x), (o, bo, y)):
            B, X = [], []
            for t, p in S: m = re.search(r'^' + k + r'\s+(\d+) : ([-\d ]+)$', t, re.M); B.append(int(m[1])); q = [int(z) for z in m[2].split()]; X.append(100 * sum(q) / len(q) / int(m[1]))
            if not (near(median(B), b, 1) and near(min(X), w[0], .1) and near(max(X), w[1], .1)): ok = False; far.append('%s %s: %s, %s%%' % (k, 'old' if b == bo else 'new', rng(B), rng(X, 2)))
    say('27', ok, '%d logs %s' % (len(n + o), '; '.join(far)))
# 29
def f29():
    n, o = split('gpu-shape-time74'); ok = True; far = []; sec = {'512x240': 1, '320x240': 2}
    for k, a, b, c in (('line 1x64', (94, 94), (94, 94), (38, 38)), ('semi 16x16', (99, 99), (99, 99), (42, 42)), ('fill 16x16', (93, 93), (93, 93), (42, 42)), ('copy 16x1', (49, 50), (48, 50), (42, 42))):
        for S, s, w in ((n, '320x240', a), (n, '512x240', b), (o, '320x240', c)):
            v = []
            for t, p in S: m = re.search(r'^' + k + r'\s+\d+ : ([-\d ]+)$', t.split(s + ' 15-bit:')[1], re.M); v.append(max(int(z) for z in m[1].split()))
            if (min(v), max(v)) != w: ok = False; far.append('%s %s %s page %s' % (k, s, rng(v), w))
    say(29, ok, '%d logs %s' % (len(n + o), '; '.join(far)))
def f30():
    n, o = split('gpu-copy3'); ok = True; far = []; W = {16: (7.0, 7.3, 3.8, 4.0), 32: (2.4, 4.6, -.2, -.2), 64: (3.8, 6.2, 1.3, 1.3), 128: (1.8, 5.2, .6, .7), 256: (.9, 5.5, .3, .3), 512: (.6, 5.1, .2, .2)}; odd = []
    for w, r in W.items():
        for S, mode, x in ((n, '320x240', r[0]), (n, '512x240', r[1]), (o, '320x240', r[2]), (o, '512x240', r[3])):
            v = []
            for t, p in S: m = re.search(mode + r'\s+copy\s+' + str(w) + r'x32\s+blank\s+(\d+)\s+active\s+(\d+)', t); v.append(100 * (int(m[2]) / int(m[1]) - 1))
            if not near(median(v), x, .11): ok = False; far.append('%s %d page %s logs %s med %.2f' % (mode, w, x, rng(v, 1), median(v)))
            if max(v) - min(v) > 2: odd.append('%s %d wide: %s' % (mode, w, rng(v, 1)))
    say(30, ok, '%d logs %s; wide spreads: %s' % (len(n + o), '; '.join(far), '; '.join(odd)))
# 33, 34
def f34():
    n, o = split('gpu-shape-time73'); ok = True; far = []
    for w, a, b in ((8, 5, 8), (16, 7, 16), (32, 6, 32), (64, 15, 64), (128, 29, 128), (512, 125, 512)):
        for S, x in ((n, a), (o, b)):
            v = [int(re.search(r'^copy %dx1\s+plain\s+\d+\s+masked\s+\d+\s+\+(\d+)' % w, t, re.M)[1]) for t, p in S]
            if not near(median(v), x): ok = False; far.append('%d: %s' % (w, rng(v)))
    e = []
    for t, p in o:
        for w, h, d in re.findall(r'^copy (\d+)x(\d+)\s+plain\s+(\d+)', t, re.M): w, h, d = int(w), int(h), int(d); e.append(abs(d - 2 - h * (1.5 * w + 13 * -(-w // 128) - 2)))
    say('33', max(e) < 60 and sum(x <= 1 for x in e) > .7 * len(e), 'old copies: %d of %d within 1 of the law, largest miss %d' % (sum(x <= 1 for x in e), len(e), max(e)))
    say(34, ok, '; '.join(far) or 'all six widths')
# 37: bit 28 after a line
def f37():
    n, o = split('gpu-shape-time3'); a = set(); b = set()
    for t, p in n + o:
        for k, x in re.findall(r'^(.*line.*?)\s+\d+\.\.\d+\s+(\d+)\.\.', t, re.M): (b if 'gour' in k else a).add(int(x))
    say(37, a == {17} and b == {79}, 'flat %s gouraud %s' % (sorted(a), sorted(b)))
# 38
def f38():
    n, o = split('clut-cost'); L = []
    for S in (n, o):
        for part in (0, 1):
            for b in ('4bit', '8bit'): v = [float(x) for t, p in S for x in re.findall(b + r'.*->\s+(-?[\d.]+) cycles', (t.split('SERIAL') + [''])[part])]; L.append(rng(v, 1))
    say(38, L == ['0.0 - 3.2', '251.4 - 253.5', '16.6 - 24.2', '252.6 - 262.8', '-0.1 - 1.1', '240.3 - 240.9', '8.8 - 10.6', '256.5 - 258.6'], ', '.join(L))
# 39
def f39():
    n, o = split('gpu-tex-opaque'); L = {}
    for t, p in n:
        a, b = (t.split('OPAQUE')[1].split('TRANSPARENT') + [''])[:2]
        for s, q in ((a, 'drawn'), (b, 'clear')):
            for k, x, y in re.findall(r'^\s+(\S+ (?:rectangle|quad))\s+256x256.*bit 26\s+(\d+)\.\.\s*(\d+)', s, re.M): L.setdefault(k + ' ' + q, []).append((int(x), int(y)))
    say(39, True, '%d logs; ' % len(n) + '; '.join(k + ' fastest ' + rng([a for a, b in v]) + ' slowest ' + rng([b for a, b in v]) for k, v in L.items()))
# 50, 51
def f50():
    n, o = split('gp0-bit25b'); W = {'copy (control)': 'F 10, W 33, F2 42', 'flat tri 20h': 'F 10, W 33, F2 42', 'flat quad 28h': 'F 5, W 28, F2 37', 'semi quad 2Ah': 'F 5, W 28, F2 37', 'shaded quad 38h': 'F 3, W 26, F2 35', 'tex quad 2Ch': 'F 2, W 25, F2 34', 'shaded tex quad 3Ch': 'F 1, W 23, F2 32', 'line 40h 1023': 'F 11, W 34, F2 43'}; c = b = 0
    for t, p in n + o:
        for k, w in W.items():
            for r in re.findall(re.escape(k) + r', \d+ words:\n((?: .*\n?)+)', t):
                for q in re.findall(r'run \d: (F \d+, W \d+, F2 \d+)', r): c += 1; b += q != w
    A = {}
    for t, p in sum(split('gp0-bit25'), []):
        for h, r in re.findall(r'^(\w+, \w+), 24 words of E6h:\n((?: .*\n)+)', t, re.M):
            for q in re.findall(r'falls at word (\d+)', r): A.setdefault(h, set()).add(int(q))
    say(50, b == 0, '%d of %d runs of gp0-bit25b as said; gp0-bit25 falls at %s' % (c - b, c, {k: sorted(v) for k, v in A.items()}))
    m2 = [re.findall(r'^\s+(\d+)\s+([01]{4})\s+([01]{4})', t, re.M) for t, p in sum(split('gpu-dreq-fill'), [])]
    say(50, all(x[1] == x[2] == ('1001' if int(x[0]) < 2 else '0000') for r in m2 for x in r), 'gpu-dreq-fill: %d rows' % sum(map(len, m2)))
# 52
def f52():
    v = {}; bad_ = 0
    for test in ('gpu-fill-480i', 'gpu-copy-480i'):
        for t, p in sum(split(test), []):
            for k, a, b, w in re.findall(r'^ (\w+)(?: \S+)?\n  bit set\s+(\d+)\.\..*\n  bit clear\s+(\d+)\.\..*\n  clear/set.*clear (\d+ of \d+)', t, re.M):
                if not int(a): bad_ += 1; continue
                v.setdefault((test[4:8], k, 'old' if is_old(p) else 'new'), []).append(100 * int(b) / int(a))
    print('          52 by kind:', {'/'.join(k): rng(x, 1) for k, x in v.items()}, 'unusable', bad_)
    il = []; W = lambda y: 47.5 < y < 50.7
    for t, p in sum(split('gpu-tex-ilace'), []):
        for k in ('every 4', 'every 8', 'base'): a, b = (re.search(k + r' 480i E1\.10=' + z + r'\s+(\d+)', t) for z in '10'); il.append(int(b[1]) / int(a[1]))
    say(52, max(il) < .52 and all(47.5 < y < 50.7 for k, x in v.items() if k[0] == 'fill' and k[2] == 'new' for y in x), 'gpu-tex-ilace (a 15-bit triangle, clipped to 128x32): %s' % rng(il, 3))
# 53, 54, 58, 60
def outside():
    n, o = split('gpu-outside2'); res = {}
    G = {'20h': 0, '22h': 0, '30h': 131, '24h': 98}
    e = [];
    for S, d in ((n, 0), (o, -2)):
        for t, p in S:
            for k, w, a, b, r in re.findall(r'^(?!\w+ 28h)\w+ (\d\dh)\s+(\w+)\s+(\d+)\.\.\d+\s+(\d+)\.\.\d+\s+([\d.]+)', t, re.M):
                e.append(abs((int(b) - int(a)) - (0 if w == 'below' else 112)))
    say(53, max(e) == 0, 'gpu-outside2: %d cells, a row costs 1.00 (below: 0) in %d' % (len(e), sum(x == 0 for x in e)))
    e = []
    for t, p in sum(split('gpu-outside3'), []):
        T = {(k, s): [int(x) for x in r.split()] for k, s, r in re.findall(r'^(\w+ \d\dh)\s+([LR])\s+((?:\d+\s*){5})$', t, re.M)}
        for k in {k for k, s in T}:
            for W, l, r in zip((16, 32, 64, 128, 256), T[k, 'L'], T[k, 'R']): e.append((k, W, l - r - (W // 2 if k[:4] in ('rect', 'flat', 'semi') else W)))
    say(54, all(x[2] == 0 for x in e), 'gpu-outside3: left less right = W/2 or W in %d of %d %s' % (sum(x[2] == 0 for x in e), len(e), sorted({x for x in e if x[2]})[:6]))
    n, o = split('gpu-outside4'); ok = True
    for k, w in (('flat 40h   H     ', (148, 20, 20, 19)), ('flat 40h   V     ', (149, 147, 20, 146)), ('flat 40h   V back', (148, 147, 147, 19)), ('flat 40h   D     ', (275, 147, 147, 19))):
        for S, d in ((n, 2), (o, 0)):
            for t, p in S: m = re.search('^' + k + r'\s+\S+\s+(\d+)\.\.\d+\s+(\d+)\.\.\d+\s+(\d+)\.\.\d+\s+(\d+)', t, re.M); ok &= tuple(map(int, m.groups())) == tuple(x + d for x in w)
    say(58, ok, 'gpu-outside4: 4 lines, 4 places, %d logs' % len(n + o))
    table(60, 'gpu-outside5', [('rect 60h', i, a, b) for i, a, b in ((0, 4254, 4565), (1, 3994, 4311), (2, 3243, 3518), (3, 2237, 2509), (4, 1223, 1461), (5, 461, 705), (6, 3995, None), (7, 3227, None), (8, 2202, None), (9, 1175, None), (10, 433, None))], tol=1.6, pre='^')
# 57: D = finding 11's set-up + 13 a gradient - 3 (the colours and U of the test's source; words as sent)
def f57():
    lg = lambda v: abs(v).bit_length() - 1 if v else 0
    n, o = split('gpu-degen'); e = {}
    base = {'flat 20h': (0, 0, 0, 0), 'semi 22h': (0, 0, 0, 0), 'shaded 30h': (129, 6, 0, 0x80), 'tex 24h': (85, 4, 16, 32), 'shtex 34h': (217, 10, 0, 0x80)}
    for S, z in ((n, 'new'), (o, 'old')):
        for t, p in S:
            for k, (a, g, d1, d2) in base.items():
                m = re.search('^' + k + r'\s+(\d+)\.\.', t, re.M); s = 26 + (a + max(2, lg(d1)) + abs(d2).bit_length() if a else 0); e.setdefault((k, z), set()).add(int(m[1]) - s - 13 * g)
    say(57, all(v == {-3} for v in e.values()), 'one point: D less set-up less 13 a gradient: %s' % {' '.join(k): sorted(v) for k, v in e.items()})
# 56, 59
def f59():
    n, o = split('gpu-rect-cached'); e = []; eo = []
    for S, L, c in ((n, e, 15), (o, eo, 13)):
        for t, p in S:
            for h, r in re.findall(r'^raw 0000h H (\d+)\s+(.*)$', t, re.M):
                for W, x in zip((8, 16, 32, 64, 128, 256), re.findall(r'(\d+)\.\.', r)): L.append(int(x) - (c + int(h) * (1 + W // 2)))
    say(59, max(map(abs, e)) == 0 and max(map(abs, eo)) <= 30, 'undrawn: new misses %s, old %s' % (sorted(set(e)), sorted(set(eo))))
# 82
def f82():
    T = {}; C = {}
    for S, z in zip(split('gpu-a0-lose4'), ('new', 'old')):
        for t, p in S:
            for a, d, k, x, s in re.findall(r'^T (\d+) (\d+) (\d+) (\d+) (\d)', t, re.M): q = T.setdefault((z, 'one' if a == '0' else 'more', int(k)), [0, 0]); q[0] += int(s); q[1] += 1
            for a, c, k, x, s in re.findall(r'^C (\d+) (\d+) (\d+) (\d+) (\d)', t, re.M): q = C.setdefault((c, int(k)), [0, 0]); q[0] += int(s); q[1] += 1
    say(82, T['new', 'one', 0][0] == T['new', 'one', 0][1] and T['new', 'one', 2][0] == 0, str({' '.join(map(str, k)): '%d/%d' % tuple(v) for k, v in sorted(T.items())})); print('          commands, stuck:', {k: '%d/%d' % tuple(v) for k, v in sorted(C.items())})
# 86
def f86():
    B = []; H = {}
    for t, p in split('gpu-fill-width1')[0]:
        for w, s, m, r in re.findall(r'^W(\d+) (\S+) (shown|blank)\s*: ([\d ]+)$', t, re.M):
            v = sorted(map(int, r.split()))
            if s == '256x256': (B if m == 'blank' else H.setdefault(int(w), [])).append((v[0], v[len(v) // 4], v[-1], sum(v) / len(v)))
    b = median(x[3] for x in B); say(86, True, 'blank: fastest %s, mean %.0f; shown means over it: %s' % (rng([x[0] for x in B]), b, {w: '%.1f%%' % (100 * (median(y[3] for y in x) / b - 1)) for w, x in sorted(H.items())}))
# 90
def f90():
    P = {}; first = {}
    for S, z in zip(split('gpu-dma-map'), ('new', 'old')):
        for t, p in S:
            for d, r in re.findall(r'^SUMMARY \d (.*?): points that lost data at blocks of 8 16 32 64: ([\d ]+) of', t, re.M):
                for bs, x in zip((8, 16, 32, 64), r.split()): P.setdefault((z, d, bs), []).append(100 * int(x) / 4096)
    say(90, all(max(v) == 0 for k, v in P.items() if k[2] < 32), str({' '.join(map(str, k)): rng(v, 1) for k, v in sorted(P.items()) if k[2] > 16}))
# 36, 25
for f in (f10, f12, f13, f14, f15, f88, f87, f16): f()
slope(20, 'gpu-dmastream', [('tri flat 8', 42.5, 71.8), ('tri flat 16', 105.8, 168.9), ('tri semi 16', 180.7, 314.8), ('tri gour 16', 190.9, 242.8), ('tri tex 16', 180.4, 243.9), ('tri gtex 16', 281.1, 281.6), ('quad flat 16', 219.1, 339.2), ('rect 78h 16', 174.3, 239.0), ('rect 7Ah 16', 298.8, 500.3), ('sprite 7Dh 16', 173.8, 238.5), ('line flat 16', 35.0, 34.1), ('line gour 16', 97.5, 97.5)], 16, 32, 4, 5)
slope(55, 'gpu-dmastream5', [('dot 68h', 27.6, 27.6), ('semi dot 6Ah', 28.7, 27.6), ('tex dot 6Dh', 27.9, 27.5), ('rect 60h 1  ', 29.7, 29.7), ('rect 60h 4  ', 31.2, 43.0), ('rect 60h 16x1', 30.0, 29.7), ('rect 60h 1x16', 72.7, 108.8), ('rect 70h 8', 62.0, 91.3), ('semi 72h 8', 88.3, 157.2), ('tex 75h 8', 62.0, 91.3)], 8, 32, 1, 2)
f27(); f29(); f30(); f34(); f37(); f38(); f39(); f50(); f52(); outside(); f57()
table(56, 'gpu-transp-cached', [('cached 0001h', 0, 2207, 2481), ('cached 0000h', 0, 2127, 2125), ('uncached 0001h', 0, 11812, 15688), ('uncached 0000h', 0, 10392, 14596)], pre='^', tol=1.1)
f59(); f82(); f86(); f90()
table(36, 'gpu-shape-time11', [('%d,%d' % (32, d), 0, a, b) for d, a, b in ((0, 68, 56), (1, 83, 73), (4, 98, 89), (8, 107, 104), (16, 124, 152), (24, 141, 200), (32, 173, 248))], pre=r'^(?:flat )?(?:line )?')
# round 3's new numbers: what a lossy upload looks like (90), an empty display range (91), the first word lost behind an upload (82)
def f90b():
    page = {('new', 32): (95, 0, 90), ('new', 64): (65, 9, 43), ('old', 32): (46, 3, 60), ('old', 64): (6, 68, 76)}
    for era, L in zip(('new', 'old'), split('gpu-dma-map')):
        for bs in (32, 64):
            a = w = n = 0; H = [0] * 64
            for t, p in L:
                for s in re.split(r'\n(?=MAP )', t)[1:]:
                    m = re.match(r'MAP (\d) .*? bs (\d+):.*?: (\d+) lost', s)
                    if int(m[2]) != bs or m[1] == '0': continue
                    n += int(m[3]); x = re.search(r'\b28 x (\d+)', re.search(r'halfwords wrong: (.*)', s)[1]); a += int(x[1]) if x else 0
                    w += sum(int(c) for v, c in re.findall(r'(\d+) x (\d+)', re.search(r'words still wanted: (.*)', s)[1]) if v != '0')
                    if m[1] == '1':
                        for r in re.findall(r'^\s+\d+  ([.A-Z]{64})', s, re.M):
                            for k, c in enumerate(r): H[k] += c != '.'
            g = (100 * a / n, 100 * w / n, 100 * sum(H[:4]) / sum(H)); say(90, all(abs(x - y) <= 2.5 for x, y in zip(g, page[era, bs])), '%s GPU, blocks of %d: 28 wrong %.1f%%, GPU waits %.1f%%, first four places %.1f%%, all logs in one; page (medians of logs) %s' % (era, bs, *g, page[era, bs]))
def f91b():
    for era, L in zip(('new', 'old'), split('gpu-tex-noscan')):
        E = []; D = []
        for t, p in L:
            q = [[int(x) for x in re.findall(r'bit 26\s+(\d+)\.\.', b)] for b in re.split(r'\n(?=(?:E|D320|D512) \()', t)[1:]]
            E += [100 * (x - y) / y for x, y in zip(q[0], q[1])]; D += [100 * (x - y) / y for x, y in zip(q[2], q[1])]
        say(91, abs(sum(E) / len(E)) < .1 and max(map(abs, E)) < .8, '%s GPU, %d drawings: empty range against 320x240 %.2f%% on average, %.2f%% at most; 512x240 against it %.2f%%' % (era, len(E), sum(E) / len(E), max(map(abs, E)), sum(D) / len(D)))
def f82b():
    new, old_ = split('gpu-a0-lose5'); C = {}
    for t, p in new:
        for m in re.findall(r'^\d S (\d+) (\d+) (\d+) (\d+) \d+ (\d)', t, re.M): x, w, h, k, st = map(int, m); C.setdefault((x, w, h, k), []).append(st)
    odd = [c for c, v in C.items() if c[3] < 2 and any(s != (1 if c[3] == 0 or c[1] <= 2 else 0) for s in v)]
    say(82, sorted(odd) == [(100, 4, 2, 0), (101, 2, 2, 1), (101, 12, 1, 1)], 'rows of gpu-a0-lose5 at 0 and 1 NOP that break the rule, new GPU: %s of %d' % (sorted(odd), sum(c[3] < 2 for c in C)))
f90b(); f91b(); f82b()
print('LOOK lines:', bad)
