"""A second reader for the findings that matter most. It shares no code with build.js, calc.js, raster.js or the law files:
another language, other parsing, and every rule written again from the formulas on the page.
  python recheck15.py [checkout] [--raster=N]     N: how many of fuzz-gpu's 2,048 programs to draw (default all)"""
import os, re, sys, math, collections
arg = [a for a in sys.argv[1:] if not a.startswith('--')]
ROOT = arg[0] if arg else os.environ.get('PS1_CONSOLE_TESTS', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
NR = next((int(a[9:]) for a in sys.argv if a.startswith('--raster=')), 2048)
BASE = os.path.join(ROOT, 'consoles').replace('\\', '/')
FILES = collections.defaultdict(list)
for d, _, fs in os.walk(BASE):
    for f in sorted(fs):
        if f.endswith('.txt'): FILES[re.sub(r'(-again)?-(SCPH-\d+|runner|unirom).*$', '', f[:-4])].append(os.path.join(d, f).replace('\\', '/'))
def rd(p):
    b = open(p, 'rb').read()
    return (b.decode('utf-16') if b[:2] in (b'\xff\xfe', b'\xfe\xff') else b.decode('latin-1')).replace('\r', '')
SLOW = re.compile(r'slowvram|2026-11-01-wh|l00-slow|FROZEN')          # GP0(03h) was not 0, or the run stopped
def old(p): return '/SCPH-1000/' in p or ('/SCPH-1001/' in p and not re.search(r'unit-2|borrowed|1001-2/|u2', p) and not NEW1001.search(p))
NEW1001 = re.compile(r'$^')
def logs(t, era=None): return [p for p in FILES[t] if not SLOW.search(p) and (era is None or (era == 'old') == old(p))]
def say(n, ok, txt): print(('ok    ' if ok else 'LOOK  ') + 'finding ' + str(n).ljust(3), txt, flush=True)
def resid(L): a = [abs(x) for x in L]; return '%d readings, %.1f%% within 1, largest %.1f' % (len(a), 100 * sum(x <= 1.01 for x in a) / len(a), max(a))
fl, ce = math.floor, math.ceil

# ---- timing laws, from the page's formulas
def flat_new(W, H):
    p = W // 2; free = 0
    for k in range(ce(W / 32)):
        n = min(32, W - 32 * k); free = max(20 + (32 * k + n) // 2, free) + (2 if k == 0 else 0) + n // 4
    return free + (H - 1) * max(4.5, 4 + p / 2, 2 + p)
def semi_new(W, H): p = W // 2; return 17 + min(7, p) + H * (7 + p + 3.5 * (W // 16))
def copy_new(W, H):
    W += W & 1; s = 0; b = 0
    while W > 0: n = min(128, W); s += ce(19 + 1.25 * n) if n <= 32 else ce(22 + 35 * n / 32); W -= n; b += 1
    return 3 + H * (s + 2 * (b - 1))
def copy_old(W, H): W += W & 1; return 2 + H * (1.5 * W + 13 * ce(W / 128) - 2)
NEW = {0: flat_new, 1: semi_new, 2: semi_new, 4: copy_new}
OLD = {0: lambda W, H: 10 + H * (6 + W // 2), 1: lambda W, H: 10 + H * (6 + ce(1.5 * W)), 2: lambda W, H: 10 + H * (6 + ce(1.5 * W)), 4: copy_old}
def wh(era, kinds, L, top):
    out = []; cross = 0
    for t in ('gpu-wh', 'gpu-whv'):
        for p in logs(t, era):
            x = rd(p)
            for m in re.finditer(r'^W (\d) (\d+) (\d+) (\d+)$' if t == 'gpu-wh' else r'^W (\d) 0 (\d+) (\d+) (\d+)$', x, re.M):
                k, W, H, d = map(int, m.groups())
                if k not in kinds or d >= 2152: continue
                e = d - L[k](W, H)
                if e > top: cross += 1; continue          # a display line starts inside it (finding 28)
                out.append(e)
    return out, cross
for n, era, kinds, name in ((71, 'new', (0,), 'new GPU, flat rectangles'), (72, 'new', (1, 2), 'new GPU, semi and mask-checked'), (32, 'new', (4,), 'new GPU, copies'), (75, 'old', (0, 1, 2, 4), 'old GPU, all four')):
    r, c = wh(era, kinds, NEW if era == 'new' else OLD, 8); say(n, sum(abs(x) <= 1.01 for x in r) / len(r) > 0.93, name + ' in gpu-wh: ' + resid(r) + ', %d rows with a line start inside' % c)
for era, f in (('new', lambda W, H: 16 + H * (5 + ce(W / 16))), ('old', lambda W, H: 10 + H * (7 + ce(W / 16)))):
    r = [int(m[3]) - f(int(m[1]), int(m[2])) for t in ('gpu-shape-time', 'gpu-shape-time2') for p in logs(t, era) for m in re.finditer(r'^fill (\d+)x(\d+)\s+(\d+)\.\.', rd(p), re.M) if int(m[3]) < 2152]
    say(73 if era == 'new' else 75, max(map(abs, r)) <= 1, era + ' GPU, fills: ' + resid(r))

# ---- triangles
def rows_of(P):                                             # pixels of each row, first and last, by exact fractions
    from fractions import Fraction as F
    A, B, C = sorted(P, key=lambda q: q[1]); out = {}
    for y in range(A[1], C[1]):
        a = A[0] + F((C[0] - A[0]) * (y - A[1]), C[1] - A[1])
        b = A[0] + F((B[0] - A[0]) * (y - A[1]), B[1] - A[1]) if y < B[1] else B[0] + F((C[0] - B[0]) * (y - B[1]), C[1] - B[1])
        out[y] = (ce(min(a, b)), ce(max(a, b)) - 1)
    return out
def lead(P):
    (x0, _), (x1, _), (x2, _) = P
    return (2 if x2 <= x1 else 1) if x1 <= x0 else (2 if x2 < x0 else 0)
def lg(v): return abs(v).bit_length() - 1 if v else 0
def setup(P): return 24 + max(2, lg(P[1][0] - P[0][0])) + lg(P[1][1] - P[0][1])
def tri_new(P, shaded):
    R = rows_of(P); L = P[lead(P)]; ys = sorted(q[1] for q in P); u = (lambda x: x - L[0]) if shaded else (lambda x: (x - L[0]) >> 1)
    if L[1] == ys[0]: walks = [list(range(ys[0], ys[2]))]
    elif L[1] == ys[2]: walks = [list(range(ys[2] - 1, ys[0] - 1, -1))]
    else: walks = [list(range(L[1] - 1, ys[0] - 1, -1)), list(range(L[1], ys[2]))]
    t = (9 if shaded else 8.5) + (0 if L[1] == ys[0] else 1.5); free = -99; first = True
    for w in walks:
        frm = L[0]
        for y in w:
            l, r = R[y]
            if r < l: t += 1 + max(0, u(l) - u(frm)); frm = l; continue
            if not first: t += 2
            first = False; make = u(r + 1) - u(frm); before = u(l) - u(frm); frm = l; n = r - l + 1; b = 0
            while b < n:
                m = min(32, n - b); last = b + m >= n
                asked = t + make if last else t + before + ((b + m) if shaded else (b + m) / 2)
                if free - asked > 24: t += free - asked - 24; asked = free - 24
                free = max(asked, free) + max(1, m // 2) / 2 + (4 if last else 0); b += m
            t += make
    return max(free - 2, t - 3)
SHAPE = {'TL': lambda W, H: ((0, 0), (W, 0), (0, H)), 'TR': lambda W, H: ((0, 0), (W, 0), (W, H)), 'TLu': lambda W, H: ((0, H), (0, 0), (W, 0))}
r = []; s = []
for p in logs('gpu-shape-time5', 'new'):
    for m in re.finditer(r'^(TL|TR) (\d+)x(\d+)\s+(\d+)\.\.\d+\s+(\d+)\.\.', rd(p), re.M):
        P = SHAPE[m[1]](int(m[2]), int(m[3])); s.append(int(m[5]) - setup(P)); r.append(int(m[4]) - int(m[5]) - tri_new(P, 0))
say(11, max(map(abs, s)) == 0, 'set-up in gpu-shape-time5: ' + resid(s))
say(74, sum(abs(x) <= 2.01 for x in r) / len(r) > 0.6, 'flat, gpu-shape-time5 TL and TR: ' + resid(r) + ' (slivers in it)')
for kind, sh in (('ft', 0), ('gt', 1)):
    r = []
    for p in logs('gpu-tri-grid', 'new'):
        H = None
        for l in rd(p).split('\n'):
            m = re.match(r'\s+H\s+:(.*)$', l)
            if m: H = [int(x) for x in m[1].split('|') if x.strip()]; continue
            m = re.match(r'\s+%s (up|dn)\s+(\d+)\s+:(.*)$' % kind, l)
            if m and H:
                W = int(m[2])
                for h, c in zip(H, m[3].split('|')):
                    d, b = map(int, c.split()); P = ((W, 0), (0, h), (W, h)) if m[1] == 'up' else ((0, 0), (W, 0), (W, h))
                    if d < 2152: r.append(d - b - tri_new(P, sh))
    say(74, max(map(abs, r)) <= 5, ('gouraud' if sh else 'flat') + ', gpu-tri-grid: ' + resid(r))
def line_new(dx, dy):
    n = max(abs(dx), abs(dy)); R = collections.OrderedDict()
    for i in range(n + 1): y = fl(0.5 + dy * i / n - (1e-7 if dy < 0 else 0)); R[y] = R.get(y, 0) + 1
    R = list(R.values())
    if dy == 0:
        W = n + 1; free = 0
        for k in range(ce(W / 32)): q = min(32, W - 32 * k); free = max(26 + 32 * k + q, free) + (2 if k == 0 else 0) + q // 4
        return free
    return 27 + R[0] + max(sum(2 + 2 * x for x in R[1:]), 4.5 * (len(R) - 1)) + min(32, R[-1]) // 4
r = [int(m[3]) - line_new(int(m[1]), int(m[2])) for t in ('gpu-shape-time11', 'gpu-shape-time60', 'gpu-shape-time61', 'gpu-shape-time62') for p in logs(t, 'new') for m in re.finditer(r'^(-?\d+),(-?\d+)\s+(\d+)\.\.', rd(p), re.M)]
say(76, sum(abs(x) <= 2.01 for x in r) / len(r) > 0.97, 'lines: ' + resid(r))

# ---- sprites that fetch, palette loads
def sprite_new(W, H, bits, load, drawn=True, U=0, cached=lambda line: False):                  # finding 77's walk
    e = {4: 16, 8: 8, 15: 4}[bits]; t = 14 + load; bus = 0; Q = []; row = None
    def write(b):
        nonlocal bus, row
        at, n, y = b
        bus = max(bus, at) + 4 + n // 4 if row != y else max(max(bus, at) + (n + 2) // 4 - 2, at + 2 + n // 4); row = y
    for y in range(H):
        t += 1; n = 0; c = before = False
        for x in range(0, W, 2):
            if x == 0 or (U + x) % e == 0:
                before = c; c = cached((U + x) // e)
                if not c:
                    while Q and max(bus, Q[0][0]) < t: write(Q.pop(0))
                    if bus > t and before: bus += 1
                    t = bus = max(t, bus) + 8; row = None
            if x == 0 and drawn: t += 1
            two = min(2, W - x); t += two == 2; n += two
            if n == 32 or x + 2 >= W: Q += [(t + 2, n, y)] if drawn else []; n = 0
    if not drawn: return t + 1
    for b in Q: write(b)
    return bus - 2
def sprite_old(W, H, bits): return 10 + H * (1 + W // 2 + 13 * ce(W / {4: 16, 8: 8, 15: 4}[bits]))
for era, law in (('new', lambda W, H, b: sprite_new(W, H, b, 0)), ('old', sprite_old)):
    r = []
    for p in logs('gpu-spr-row', era):
        for b, body in re.findall(r'^([84])b fill:\n((?:\s+\d+ : [\d ]+\n)+)', rd(p), re.M):
            for l in body.strip().split('\n'):
                W, d = l.split(':'); r += [int(d.split()[h - 1]) - law(int(W), h, int(b)) for h in (1, 2, 3) if law(int(W), h, int(b)) < 1350]
    say(77, max(map(abs, r)) <= 1, era + ' GPU, gpu-spr-row: ' + resid(r))
r = []; u = []
for p in logs('gpu-spr-mix7'):
    for b, w, h, k, d in re.findall(r'^(\d+) 64 cold\s+(\d+)x(\d+) +a0 +(all|none)\s+(\d+)', rd(p), re.M):
        x = sprite_new(int(w), int(h), int(b), {'4': 24, '8': 271, '15': 0}[b], k == 'all')
        if x < 1350: (r if k == 'all' else u).append(int(d) - x)
say(77, sum(abs(x) <= 1 for x in r) / len(r) > .97 and max(map(abs, u)) == 0, 'gpu-spr-mix7, cold: drawn ' + resid(r) + '; undrawn ' + resid(u))
r = []
for p in logs('gpu-spr-fill2', 'new'):
    for u, w, d in re.findall(r'^G u(\d+) w(\d+)\s+(\d+)\.\.', rd(p), re.M):
        x = sprite_new(int(w), 16, 4, 0, True, int(u), lambda l: l < 4)
        if x < 1350 and max(0, 64 - int(u)) != 64: r.append(int(d) - x)
say(77, sum(abs(x) <= 2 for x in r) == len(r), 'gpu-spr-fill2, partly cached, without the rows that start with 64 cached pixels: ' + resid(r))
whole = collections.defaultdict(set)
for p in logs('gpu-fifo-cpuover3'):
    H = collections.defaultdict(dict)
    for m, k, h in re.findall(r'^R (\d) (\d+) \d+ \d+ (\w+) \d', rd(p), re.M): H[m][int(k)] = h
    for m in H: whole[m].add(5 + max(k for k in H[m] if all(H[m][i] == H[m][0] for i in range(k + 1))))
say(17, dict(whole) == {'0': {18}, '1': {18}, '2': {18}, '3': {16}}, 'words that fit behind a sprite, a rectangle, both by DMA2, a quad: ' + str([sorted(whole[m]) for m in '0123']))
g = collections.defaultdict(set)
for p in logs('gpu-clut-ready'):
    x = rd(p); v = dict(re.findall(r'^(s[48][cr]) .*\n\s+28:.*k=(\d+)\)', x, re.M))
    for k in '48': g[('old' if old(p) else 'new') + ' ' + k + '-bit'].add(int(v['s' + k + 'r']) - int(v['s' + k + 'c']))
say(70, g['new 4-bit'] == {24} and g['new 8-bit'] == {271} and g['old 4-bit'] == {20} and g['old 8-bit'] == {260}, 'palette loads ' + str(dict(g)))

# ---- FIFO, ready bits, DMA2 blocks, resets
dots = collections.defaultdict(set)
for p in logs('fifo-burst'):
    for k, n in re.findall(r'^\s+(PACED|IDLE|FILL|COPY)\s+burst.*dots\s+(\d+)/64', rd(p), re.M): dots[k].add(int(n))
say(17, dots['FILL'] == {9} and dots['COPY'] == {9} and dots['PACED'] == {64}, 'dots drawn of 64: ' + str({k: sorted(v) for k, v in dots.items()}))
one = two = bad = 0
for p in logs('gpu-stat28'):
    for m in re.finditer(r'(x[12]) shown\s+: E (\d+)\n\s+D 8\.\.32768: (.*)\n', rd(p)):
        for i, d in enumerate(m[3].split()):
            if d == '-' or i == 0: continue
            half = int(m[2]) / (2 if m[1] == 'x2' else 1)
            if 8 << i >= half: continue
            if d == ('0' if m[1] == 'x2' else '8'): one += m[1] == 'x1'; two += m[1] == 'x2'
            else: bad += 1
say(83, bad == 0, 'bit 28 back while drawing in %d readings, clear with a second one waiting in %d, other %d' % (one, two, bad))
ok = n = 0; firsts = set()
for p in logs('gpu-dmabs5'):
    for B, f, w, left in re.findall(r'^3000 (\d+) (-?\d+) (\d+) (\d+) ', rd(p), re.M):
        B, f, w, left = map(int, (B, f, w, left)); n += 1; ok += left == 4096 - ((B - 1) % 64 + 1) and (w == 0) == (B <= 64)
        if B > 64: firsts.add(f)
say(89, ok == n, '%d of %d blocks; first wrong word %d to %d' % (ok, n, min(firsts), max(firsts)))
lost = collections.defaultdict(list)
for p in logs('gpu-dma-map'):
    for bs, pts, l in re.findall(r'^MAP \d .*? bs (\d+): .*?, (\d+) points.*: (\d+) lost', rd(p), re.M): lost[int(bs)].append(100 * int(l) / int(pts))
say(90, max(lost[8] + lost[16]) == 0 and min(lost[32]) > 2, 'percent lost: ' + ', '.join('%d words %.1f - %.1f' % (k, min(v), max(v)) for k, v in sorted(lost.items())))
c = collections.Counter()
for p in logs('gpu-abort'):
    for k, px, bits in re.findall(r'^\s+(FILL|RECT|TRI|GTRI)\s+N\s+\d+ \| px\s+(\d+) .*after reset (\d+)', rd(p), re.M):
        whole = int(px) == (65536 if k in ('FILL', 'RECT') else 32640)
        if int(px): c[('old' if old(p) else 'new', 'whole' if whole else 'cut', bits)] += 1
say(16, set(c) == {('new', 'cut', '001'), ('new', 'whole', '101'), ('old', 'cut', '101'), ('old', 'whole', '101')}, 'bits 26 27 28 after GP1(01h): ' + str(dict(c)))

# ---- findings 61 to 70: a whole GPU's drawing from the page's text, for fuzz-gpu's random programs
M32 = 0xFFFFFFFF
def sx(v): v &= 0x7FF; return v - 0x800 if v & 0x400 else v
def tdiv(a, b): q = abs(a) // abs(b); return q if (a < 0) == (b < 0) else -q
def away(a, b): return -((-a) // b) if a > 0 else a // b           # b > 0: rounded away from zero
DT = ((-4, 0, -3, 1), (2, -2, 3, -1), (-3, 1, -4, 0), (3, -1, 2, -2))
class GPU:
    def __init__(g, kind): g.k = kind; g.v = [0] * (1024 * 512); g.e1 = g.tw = g.mask = g.ox = g.oy = g.x0 = g.y0 = 0; g.x1 = g.y1 = 1023; g.at = None; g.deep = 0; g.pal = [0] * 256
    def put(g, x, y, c, semi, tex):
        if not (g.x0 <= x <= g.x1 and g.y0 <= y <= g.y1): return
        i = (y & 511) * 1024 + (x & 1023); b = g.v[i]
        if g.mask & 2 and b & 0x8000: return
        if semi and (not tex or c & 0x8000):
            m = g.e1 >> 5 & 3; o = c & 0x8000
            for s in (0, 5, 10):
                B = b >> s & 31; F = c >> s & 31
                o |= ((B + F) >> 1 if m == 0 else min(B + F, 31) if m == 1 else max(B - F, 0) if m == 2 else min(B + (F >> 2), 31)) << s
            c = o
        g.v[i] = c | (0x8000 if g.mask & 1 else 0)
    def dith(g, p, x, y, on): return max(0, min(31, (p + (DT[y & 3][x & 3] if on else 0)) >> 3))
    def load(g, cl):
        d = g.e1 >> 7 & 3
        if d < 2 and (cl != g.at or d > g.deep):
            for i in range(256 if d else 16): g.pal[i] = g.v[(cl >> 6 & 511) * 1024 + ((cl & 63) * 16 + i & 1023)]
            g.at = cl; g.deep = d
    def wu(g, u): m = (g.tw & 31) * 8; return u & 255 & ~m | (g.tw >> 10 & 31) * 8 & m
    def wv(g, v): m = (g.tw >> 5 & 31) * 8; return v & 255 & ~m | (g.tw >> 15 & 31) * 8 & m
    def texel(g, u, v):                                      # u, v behind the window
        d = g.e1 >> 7 & 3; r = ((g.e1 & 16) * 16 + v & 511) * 1024; X = (g.e1 & 15) * 64
        if d >= 2: return g.v[r + (X + u & 1023)]
        w = g.v[r + (X + (u >> (1 if d else 2)) & 1023)]
        return g.pal[w >> (u & 1) * 8 & 255 if d else w >> (u & 3) * 4 & 15]
    def mod(g, t, col, x, y, on):
        o = t & 0x8000
        for s, c in zip((0, 5, 10), col): o |= g.dith((t >> s & 31) * (c & 0xF8 if g.k == 'old' else c) >> 4, x, y, on) << s
        return o
    def tri(g, V, gour, tex, semi, raw):                    # V: (x, y, (r, g, b), u, v)
        x0, y0 = V[0][:2]; x1, y1 = V[1][:2]; x2, y2 = V[2][:2]
        L = V[(2 if x2 <= x1 else 1) if x1 <= x0 else (2 if x2 < x0 else 0)]
        det = (x1 - x0) * (y2 - y1) - (x2 - x1) * (y1 - y0)
        if not det: return
        def grad(f):
            a, b, c = map(f, V); return (f(L) * 4096 + 2048, tdiv(((b - a) * (y2 - y1) - (c - b) * (y1 - y0)) * 4096, det), tdiv(((x1 - x0) * (c - b) - (x2 - x1) * (b - a)) * 4096, det))
        G = [grad(lambda q, i=i: q[2][i]) for i in range(3)] if gour else None; T = [grad(lambda q: q[3]), grad(lambda q: q[4])] if tex else None
        A, B, C = sorted(V, key=lambda q: q[1]); on = g.e1 >> 9 & 1 and (gour or (tex and not raw))
        S = lambda p, q: away((q[0] - p[0]) << 32, q[1] - p[1]); X = lambda p: (p[0] << 32) + (1 << 32) - 2048
        long = S(A, C); up = S(A, B) if B[1] > A[1] else 0; dn = S(B, C) if C[1] > B[1] else 0
        for y in range(A[1], C[1]):
            a = X(A) + long * (y - A[1]) >> 32; b = (X(A) + up * (y - A[1]) if y < B[1] else X(B) + dn * (y - B[1])) >> 32
            if not g.y0 <= y <= g.y1: continue
            for x in range(max(min(a, b), g.x0), min(max(a, b), g.x1 + 1)):
                at = lambda q: q[0] + q[1] * (x - L[0]) + q[2] * (y - L[1]) >> 12 & 255
                col = [at(q) for q in G] if gour else V[0][2]
                if tex:
                    t = g.texel(g.wu(at(T[0])), g.wv(at(T[1])))
                    if t: g.put(x, y, t if raw else g.mod(t, col, x, y, on), semi, 1)
                else: g.put(x, y, sum(g.dith(c, x, y, on) << 5 * i for i, c in enumerate(col)), semi, 0)
    def line(g, a, b, semi):                                # a, b: (x, y, colour)
        n = max(abs(b[0] - a[0]), abs(b[1] - a[1]))
        if a[0] >= b[0] and n: a, b = b, a
        st = lambda d: away(d << 32, n) if n else 0
        X = (a[0] << 32) + (1 << 31) - 1024; dy = b[1] - a[1]; Y = (a[1] << 32) + (1 << 31) - (1024 if dy < 0 else 0)
        c = [q * 4096 + 2048 for q in a[2]]; dc = [tdiv((q - p) * 4096, n) if n else 0 for p, q in zip(a[2], b[2])]; on = g.e1 >> 9 & 1
        for _ in range(n + 1):
            x, y = X >> 32, Y >> 32; g.put(x, y, sum(g.dith(q >> 12, x, y, on) << 5 * i for i, q in enumerate(c)), semi, 0)
            X += st(b[0] - a[0]); Y += st(dy); c = [p + q for p, q in zip(c, dc)]
    def rect(g, x, y, w, h, col, u, v, tex, semi, raw):
        d = g.e1 >> 7 & 3; m = 15 if d == 0 else 7 if d == 1 else 3; fx = g.k != 'old' and g.e1 >> 12 & 1; fy = g.k != 'old' and g.e1 >> 13 & 1
        for j in range(h):
            for i in range(w):
                X, Y = sx(x + i), sx(y + j)
                if not tex: g.put(X, Y, sum((c >> 3) << 5 * k for k, c in enumerate(col)), semi, 0); continue
                if fx: a = g.wu((u | 1) - i)
                else:
                    a = g.wu(u + (i & ~1))
                    if i & 1 and a & m != m: a += 1
                t = g.texel(a, g.wv(v - j if fy else v + j))
                if t: g.put(X, Y, t if raw else g.mod(t, col, X, Y, 0), semi, 1)
    def fill(g, c, x, y, w, h):
        W = ((w & 1023) + 15) & ~15; X = x & (0x3F8 if g.k == 'psone' else 0x3F0); odd = g.k == 'old' and x & 15 == 15; c = sum((c >> 8 * i & 255) >> 3 << 5 * i for i in range(3))
        for j in range(h & 511):
            for i in range(W): g.v[(y + j & 511) * 1024 + (X + i + (16 if odd and not i & 1 else 0) & 1023)] = c
    def run(g, c):
        op = c[0] >> 24; rgb = lambda w: (w & 255, w >> 8 & 255, w >> 16 & 255)
        if op == 2: g.fill(c[0], c[1] & 0xFFFF, c[1] >> 16, c[2] & 0xFFFF, c[2] >> 16)
        elif op == 0x80:
            w = (c[3] - 1 & 1023) + 1; h = ((c[3] >> 16) - 1 & 511) + 1
            for j in range(h):
                R = [g.v[((c[1] >> 16) + j & 511) * 1024 + ((c[1] & 0xFFFF) + i & 1023)] for i in range(w)]
                for i in range(w): g.wr((c[2] & 0xFFFF) + i, (c[2] >> 16) + j, R[i])
        elif op == 0xA0:
            w = c[2] & 0xFFFF
            for i in range(w * (c[2] >> 16)): g.wr((c[1] & 0xFFFF) + i % w, (c[1] >> 16) + i // w, c[3 + i // 2] >> 16 * (i & 1) & 0xFFFF)
        elif op >> 5 == 1:
            go, q, tx, se, raw = op >> 4 & 1, op >> 3 & 1, op >> 2 & 1, op >> 1 & 1, op & 1; V = []; i = 0
            for k in range(3 + q):
                if k == 0 or go: col = rgb(c[i]); i += 1
                xy = c[i]; i += 1; u = v = 0
                if tx:
                    u, v = c[i] & 255, c[i] >> 8 & 255
                    if k == 0: cl = c[i] >> 16
                    if k == 1: g.e1 = g.e1 & ~0x1FF | c[i] >> 16 & 0x1FF
                    i += 1
                V.append((sx(xy) + g.ox, sx(xy >> 16) + g.oy, col, u, v))
            if tx: g.load(cl)
            for T in ([V[0:3], V[1:4]] if q else [V]):
                g.tri(T, go, tx, se, raw and tx)
        elif op >> 5 == 2:
            go = op >> 4 & 1; V = []; i = 0; col = None
            while i < len(c):
                if len(V) >= 2 and c[i] & 0xF000F000 == 0x50005000 and op >> 3 & 1: break
                if col is None or go: col = rgb(c[i]); i += 1
                V.append((sx(c[i]) + g.ox, sx(c[i] >> 16) + g.oy, col)); i += 1
            for a, b in zip(V, V[1:]): g.line(a, b, op >> 1 & 1)
        elif op >> 5 == 3:
            tx = op >> 2 & 1; z = op >> 3 & 3; u = v = 0
            if tx: u, v = c[2] & 255, c[2] >> 8 & 255; g.load(c[2] >> 16)
            w, h = (c[-1] & 1023, c[-1] >> 16 & 511) if z == 0 else ((1, 8, 16)[z - 1],) * 2
            g.rect(sx(c[1]) + g.ox, sx(c[1] >> 16) + g.oy, w, h, rgb(c[0]), u, v, tx, op >> 1 & 1, op & 1 and tx)
    def wr(g, x, y, c):
        i = (y & 511) * 1024 + (x & 1023)
        if not (g.mask & 2 and g.v[i] & 0x8000): g.v[i] = c | (0x8000 if g.mask & 1 else 0)
RN = [0]
def rnd(): r = RN[0]; r ^= r << 13 & M32; r ^= r >> 17; r ^= r << 5 & M32; RN[0] = r; return r
def col(): return rnd() & 0xFFFFFF if rnd() % 3 else 0x808080
def clut(): return 256 + rnd() % 8 << 6 | 32
def page(): a = rnd() % 4; return 8 | a << 5 | rnd() % 3 << 7
def coord(cx, cy, cs):
    if rnd() % 8 == 0: x = rnd() % 512 - 200; y = rnd() % 400 - 150
    else: x = cx + rnd() % (cs * 2 + 1) - cs; y = cy + rnd() % (cs * 2 + 1) - cs
    return (y & 0x7FF) << 16 | x & 0x7FF
def pair(a, b): h = rnd() % a; return h << 16 | rnd() % b
def command(cx, cy, cs):
    k = rnd() % 16; c = []
    if k < 8:
        q, go, t, s, r = [rnd() & 1 for _ in range(5)]; op = 0x20 | go << 4 | q << 3 | t << 2 | s << 1 | (r if t else 0)
        for i in range(3 + q):
            if i == 0: c.append(op << 24 | col())
            elif go: c.append(col())
            c.append(coord(cx, cy, cs))
            if t: w = rnd() & 0xFFFF; c.append(w | (clut() << 16 if i == 0 else page() << 16 if i == 1 else 0))
    elif k < 11:
        p, go, s = [rnd() & 1 for _ in range(3)]; op = 0x40 | go << 4 | p << 3 | s << 1; n = 2 + rnd() % 4 if p else 2
        for i in range(n):
            if i == 0: c.append(op << 24 | col())
            elif go: c.append(col())
            c.append(coord(cx, cy, cs))
        if p: c.append(0x55555555)
    elif k < 14:
        z = rnd() & 3; t, s, r = [rnd() & 1 for _ in range(3)]; c = [(0x60 | z << 3 | t << 2 | s << 1 | (r if t else 0)) << 24 | col(), coord(cx, cy, cs)]
        if t: w = rnd() & 0xFFFF; c.append(w | clut() << 16)
        if not z: c.append(pair(64, 64))
    else:
        z = rnd() % 3
        if z == 0: c = [0x02000000 | col(), pair(128, 128), pair(64, 64)]
        elif z == 1: c = [0x80000000, pair(128, 128), pair(128, 128)]; h = 1 + rnd() % 32; c.append(h << 16 | 1 + rnd() % 32)
        else: c = [0xA0000000, pair(128, 128), 4 << 16 | 4] + [rnd() for _ in range(8)]
    return c
def picture(kind, count):
    g = GPU(kind); RN[0] = 0x12345678; H = []
    for (X, Y, W, n, k, keep) in ((512, 0, 256, 256 * 128, 11, 0xFFFF0000), (512, 256, 256, 1024, 7, 0xFFFF)):
        for i in range(n):
            w = rnd(); w = w & keep if i % k == 0 else w; o = (Y + i * 2 // W) * 1024 + X + i * 2 % W; g.v[o] = w & 0xFFFF; g.v[o + 1] = w >> 16
    for ident in range(count):
        RN[0] = 0x9E3779B9 * (ident + 1) & M32; rnd(); rnd(); g.fill(col(), 0, 0, 256, 256)
        a = (0, 0, 127, 127)
        if rnd() % 4 == 0: x1 = rnd() % 64; y1 = rnd() % 64; x2 = x1 + rnd() % 128; a = (x1, y1, x2, y1 + rnd() % 128)
        g.x0, g.y0, g.x1, g.y1 = a; g.ox = rnd() % 65 - 32 if rnd() & 1 else 0; g.oy = rnd() % 65 - 32 if rnd() & 1 else 0
        n = 1; e = page(); e |= (rnd() & 1) << 9; e |= (rnd() & 1) << 10; g.e1 = e | (rnd() & 3 if rnd() % 8 == 0 else 0) << 12
        g.tw = rnd() & 0xFFFFF if rnd() % 5 == 0 else 0; g.mask = rnd() & 3 if rnd() % 4 == 0 else 0
        for _ in range(1 + rnd() % 6):
            cx = rnd() % 160 - 16; cy = rnd() % 160 - 16; g.run(command(cx, cy, (8, 24, 64, 160)[rnd() % 4]))
        g.at = None; g.deep = 0; bands = []            # GP0(01h) before the read
        for b in range(8):
            h = 2166136261
            for y in range(b * 16, b * 16 + 16):
                for x in range(128): h = (h ^ g.v[y * 1024 + x]) * 16777619 & M32
            bands.append('%04x' % ((h ^ h >> 16) & 0xFFFF))
        H.append(bands)
    return H
if NR:
    P = {}; ok = n = 0; miss = collections.Counter(); runs = 0
    for p in logs('fuzz-gpu'):
        kind = 'old' if old(p) else 'psone' if '/SCPH-101/' in p else 'new'
        if kind not in P: P[kind] = picture(kind, NR)
        runs += 1
        for m in re.finditer(r'^V (\d+) \d+((?: [0-9a-f]{4}){8})', rd(p), re.M):
            i = int(m[1])
            if i < NR:
                for a, b in zip(m[2].split(), P[kind][i]):
                    n += 1; ok += a == b
                    if a != b: miss[i] += 1
    say('61 to 70', ok == n and n > 0, '%d of %d picture hashes, %d logs, %d programs%s' % (ok, n, runs, NR, '' if ok == n else ', first misses ' + str(sorted(miss)[:12])))
