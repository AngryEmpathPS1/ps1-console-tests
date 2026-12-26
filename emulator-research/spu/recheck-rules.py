"""A second reader for the findings that matter most. It shares no code with check.js and its readers:
another language, other parsing, and the voice, the noise and the reverb written again from the formulas on the page.
  python spu/recheck-rules.py [path of another checkout]    (needs Python 3 only; some minutes)"""
import glob, json, os, re, sys, math, collections
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.environ.get('PS1_CONSOLE_TESTS', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
BASE = os.path.join(ROOT, 'consoles').replace('\\', '/')
FILES = collections.defaultdict(list)
for d, _, fs in os.walk(BASE):
    for f in sorted(fs):
        if f.endswith('.txt'): FILES[re.sub(r'(-again)?-(SCPH-\d+|runner|unirom).*$', '', f[:-4])].append(os.path.join(d, f).replace('\\', '/'))
def logs(t, want='', no=None): return [p for p in FILES[t] if want in p and not (no and re.search(no, p))]
def rd(p): return open(p, encoding='latin-1').read().replace('\r', '')
def short(p): return p[len(BASE) + 1:].split('/')[0][5:] + (' #2' if '/unit-2/' in p or '/borrowed' in p else '')
def c16(x): return -32768 if x < -32768 else 32767 if x > 32767 else x
def s16(x): return (x & 0xFFFF) - ((x & 0x8000) << 1)
def say(n, ok, txt): print(('ok    ' if ok else 'LOOK  ') + 'finding ' + str(n).ljust(3), txt)
def rng(a): return '%s - %s (%d)' % (round(min(a), 2), round(max(a), 2), len(a))

# ---- findings 44, 45, 46, 47, 48, 49, 52: a voice from the page's formulas
G = [None] * 512
def gauss(): return json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'tables.json')))['gauss']
G = gauss(); A = [0, 60, 115, 98, 122]; B = [0, 0, -52, -55, -60]
def decode(blk, p1, p2):
    sh, fl = blk[0] & 15, blk[0] >> 4; a, b = (A[fl], B[fl]) if fl < 5 else (0, 0); out = []
    for i in range(28):
        n = (blk[2 + i // 2] >> (4 * (i & 1))) & 15; x = s16(n << 12); t = x >> sh if sh < 13 else (-128 if x < 0 else 0)
        s = c16(t + ((((p1 * a) >> 5) + ((p2 * b) >> 5)) >> 1)); out.append(s); p2, p1 = p1, s
    return out, p1, p2
def voice(ram, start, pitch, a1, a2, on, c, mod=None, n=512, tick=None):
    ring = [0] * n; q = []; addr = start; rep = start; p1 = p2 = 0; ends = {}
    def more():
        nonlocal addr, rep, p1, p2
        blk = ram[addr:addr + 16]
        if blk[1] & 4: rep = addr
        s, p1, p2 = decode(blk, p1, p2)
        if blk[1] & 1 and not blk[1] & 2: ends[len(q) // 28] = 1
        q.extend(s); addr = rep if blk[1] & 1 else addr + 16
    pos = 0; lev = 0; ph = 'A'; dead = False; maxP = 1; low = 0
    for i in range(on - 2, n):
        k = pos >> 12
        while len(q) < k + 32: more()
        if dead: break
        if ends and (k // 28) in ends and k % 28 >= 16: dead = True   # this sample still sounds, the next does not
        if i >= on:
            if ph == 'A': r, dec, ex = (a1 >> 8) & 127, 0, a1 >> 15
            elif ph == 'D': r, dec, ex = ((a1 >> 4) & 15) << 2, 1, 1
            else: r, dec, ex = (a2 >> 6) & 127, (a2 >> 14) & 1, a2 >> 15
            sh, st = r >> 2, r & 3; P = min(32768, 1 << max(0, sh - 11)); d = (-8 + st if dec else 7 - st) << max(0, 11 - sh)
            if ex and not dec and lev >= 0x6000:
                if sh < 10: d >>= 2
                elif sh == 10: d >>= 1; P *= 2
                elif sh < 30: P = min(32768, P * 4)
                else: P = 32                       # finding 48: rate 79h
            if ex and dec: d = (d * lev) >> 15
            maxP = max(maxP, P)
            stepped = r != 127 and ((i + c) & (P - 1)) == P // 2 and not low
            low = 0
            if stepped:
                was = lev; lev += d
                if lev > 32767: lev = 32767
                if lev < 0 and was <= 0: lev = 0
            e = lev
            g = (pos >> 4) & 255
            o = (((G[255 - g] * q[k]) >> 14) + ((G[511 - g] * q[k + 1]) >> 14) + ((G[256 + g] * q[k + 2]) >> 14) + ((G[g] * q[k + 3]) >> 14)) >> 1
            ring[i] = (o * e) >> 15
            if lev < 0: lev = 0; low = 1                 # the next sample is 0, without a step
            if stepped and ph == 'A' and lev == 32767: ph = 'D'
            elif stepped and ph == 'D' and lev < ((a1 & 15) + 1) * 0x800: ph = 'S'
        s = pitch
        if mod: s = ((s16(pitch) * ((mod[i] & ~1) + 0x8000)) >> 15) & 0xFFFF
        pos += min(s, 0x3FFF)
    return ring, maxP
M32 = 0xFFFFFFFF
def program(i):
    st = [(0x9E3779B9 * (i + 1)) & M32]
    def r():
        x = st[0]; x ^= (x << 13) & M32; x ^= x >> 17; x ^= (x << 5) & M32; st[0] = x; return x
    r(); r(); ram = bytearray(0x1000 + 4 * 128 + 64)
    for v in range(4):
        at, mode = r() % 8, r() % 4
        for k in range(8):
            q = 0x1000 + v * 128 + k * 16; f = r() % 5; ram[q] = (f << 4) | (r() % 13 if mode == 0 else 4 + r() % 9)
            ram[q + 1] = (4 if k == at else 0) | ((3 if r() & 1 else 1) if k == 7 else 0)
            for j in range(2, 16): ram[q + j] = r() & 255
    V = []
    for v in range(4):
        p = 0x400 + r() % 0x1C00
        if r() % 4 == 0: p = r() & 0x3FFF
        a = (r() & 0x7F00) | (r() & 0xFF); a |= 0 if r() % 3 else 0x8000; V.append((0x1000 + v * 128, p, a, r() & 0xFFFF))
    return ram, V, (0 if r() % 3 else r() & 0x0A)
def fnv(s):
    f = next((i for i, x in enumerate(s) if x), 512); h = 2166136261
    for x in s[f:f + 400]: x &= 0xFFFF; h = ((h ^ (x & 255)) * 16777619) & M32; h = ((h ^ (x >> 8)) * 16777619) & M32
    return f, h
PR = [program(i) for i in range(512)]
def play(i, k, on, c):
    ram, V, pm = PR[i]; m = None; mp = 1
    if pm >> k & 1: m, mp = voice(ram, *V[k - 1], on, c)
    ring, P = voice(ram, *V[k], on, c, m); return ring, max(P, mp)
def fuzz(p):
    W = {}
    for m in re.finditer(r'^S (\d+) (\d+) (\w+) (\d+) (\w+) ', rd(p), re.M): W[int(m[1]), 1] = (int(m[2]), int(m[3], 16)); W[int(m[1]), 3] = (int(m[4]), int(m[5], 16))
    best = (0, 8, 0); cand = {}
    for on in (8, 9):
        # voices whose period stays at 1 fix the class; those with short periods the counter
        for i, k in W: 
            if len(cand.setdefault(on, [])) < 40:
                r, P = play(i, k, on, 0)
                if 64 <= P <= 512: cand[on].append((i, k))
        for c in range(512):
            n = 0
            for i, k in cand[on]:
                if fnv(play(i, k, on, c)[0]) == W[i, k]: n += 1
                elif n == 0 and (i, k) == cand[on][5]: break
            if n > best[0]: best = (n, on, c)
    _, on, c = best; ok = 0
    for i, k in W:
        r, P = play(i, k, on, c)
        if fnv(r) == W[i, k]: ok += 1
        elif P > 512: ok += any(fnv(play(i, k, on, c + 512 * t)[0]) == W[i, k] for t in range(64))
    return ok, len(W), on, c

# ---- the reverb, from finding 64 and 66
TAP = [-1, 0, 2, 0, -0xA, 0, 0x23, 0, -0x67, 0, 0x10A, 0, -0x268, 0, 0x534, 0, -0xB90, 0, 0x2806, 0x4000]; TAP += TAP[-2::-1]
SMALL = 'dAPF1 dAPF2 vIIR vCOMB1 vCOMB2 vCOMB3 vCOMB4 vWALL vAPF1 vAPF2 mLSAME mRSAME mLCOMB1 mRCOMB1 mLCOMB2 mRCOMB2 dLSAME dRSAME mLDIFF mRDIFF mLCOMB3 mRCOMB3 mLCOMB4 mRCOMB4 dLDIFF dRDIFF mLAPF1 mRAPF1 mLAPF2 mRAPF2 vLIN vRIN'.split()
VAL = [int(x, 16) for x in '0033 0025 70F0 4FA8 BCE0 4410 C0F0 9C00 5280 4EC0 03E4 031B 03A4 02AF 0372 0266 031C 025D 025C 018E 022F 0135 01D2 00B7 018F 00B5 00B4 0080 004C 0026 8000 8000'.split()]
def rev(over, x, steps, half, first):
    R = {n: (s16(v) if n[0] == 'v' else v * 4) for n, v in zip(SMALL, VAL)}; R.update(over); L = 4000; mem = [0] * L; cur = 0
    P = lambda a, b: (a * b) >> 14
    neg = lambda v: 32767 if v == -32768 else -v
    for s in range(steps):
        for side in 'LR':
            if s == steps - 1 and side == 'R' and half: break
            n = first + 2 * s + (side == 'R'); o = 'R' if side == 'L' else 'L'
            i = c16(sum(P(t, x[n - j] if 0 <= n - j < len(x) else 0) for j, t in enumerate(TAP)) >> 1)
            at = lambda q, d=0: (cur + q + d) % L
            for dst, sr in ((f'm{side}SAME', f'd{side}SAME'), (f'm{side}DIFF', f'd{o}DIFF')):
                q = c16((P(mem[at(R[sr])], R['vWALL']) + P(i, R[f'v{side}IN'])) >> 1); old = mem[at(R[dst], -1)]
                if R['vIIR'] == -32768: v = c16(-q - 2 * old) if old != -32768 else c16(-q)
                else: v = c16((P(q, R['vIIR']) + P(old, (32768 - R['vIIR']) & ~1)) >> 1)
                R['_' + dst] = v
            for dst in (f'm{side}SAME', f'm{side}DIFF'): mem[at(R[dst])] = R['_' + dst]
            C = sum(P(mem[at(R[f'm{side}COMB{j}'])], R[f'vCOMB{j}']) for j in (1, 2, 3, 4))
            f1 = mem[at(R[f'm{side}APF1'], -R['dAPF1'])]; a1 = c16((C + P(f1, neg(R['vAPF1']))) >> 1); mem[at(R[f'm{side}APF1'])] = a1
            f2 = mem[at(R[f'm{side}APF2'], -R['dAPF2'])]; mem[at(R[f'm{side}APF2'])] = c16(f1 + ((P(a1, R['vAPF1']) + P(f2, neg(R['vAPF2']))) >> 1))
        cur = (cur + 1) % L
    return mem
def areas(t):
    out = {}; name = None
    for l in t.split('\n'):
        m = re.match(r'(\w*) ?IMPULSE, 1,000\.5 steps', l)
        if m: name = m[1]; out[name] = {}; continue
        m = re.match(r' +([0-9a-f]{5}):((?: [0-9a-f]{4}){16})', l)
        if m and name is not None:
            for j, v in enumerate(m[2].split()): out[name][(int(m[1], 16) - 0x7E0C0) // 2 + j] = s16(int(v, 16))
        elif l[:1].isalnum(): name = None
    return out

if __name__ == '__main__':
    # 44: the decoder on hwtests/spu-adpcm is read through voice 1's ring by check.js; here every voice of three consoles (all filters, shifts to 12)
    for want in ('SCPH-7001/', 'SCPH-1000/', 'SCPH-7502/'):
        p = logs('fuzz-spu', want)[0]; ok, n, on, c = fuzz(p); say('44-49, 52', ok == n, f'{short(p)}: {ok} of {n} voices, first sound at {on}, counter {c}')
    # 64, 66
    ram = bytearray(0x1100); ram[0x1000 + 18] = 7
    raw = [((g * 28672) >> 14) >> 1 for g in (G[0], G[256], G[511], G[255])]           # one 7000h sample at pitch 1000h through the four taps
    dry = [((v * 0x7FFF) >> 15) * 0x7FFE >> 15 for v in raw]
    case = {'CONTROL': {}, 'APF': {'vAPF1': -32768, 'vAPF2': -32768}, 'APF1': {'vAPF1': -32768}, 'IIR': {'vIIR': -32768}, '': {}}
    for t, want in (('spu-reverb-edge', ''), ('spu-reverb', 'SCPH-1000/'), ('spu-reverb', 'SCPH-7502/')):
        for p in logs(t, want):
            for name, a in areas(rd(p)).items():
                best = 0
                for lead in range(27, 34):
                    for steps in (1000, 1001):
                        for half in (0, 1):
                            m = rev(case[name], [0] * 60 + dry, steps, half, lead) if best < 4000 else None
                            if m: best = max(best, sum(m[i] == a.get(i, 0) for i in range(4000)))
                say('64, 66', best == 4000, f'{short(p)} {name or "Studio Small"}: {best} of 4000')
    # 50: the noise register's steps, from the sign bits of 512 samples: one count N for all rows of a log, tick k = N / 2^(14 - shift)
    ok = n = 0; few = []
    MOVE = [{1, 3, 5, 7}, {1, 2, 3, 5, 7}, {1, 2, 3, 5, 6, 7}, {1, 2, 3, 4, 5, 6, 7}]
    for p in logs('spu-noise'):
        rows = []
        for m in re.finditer(r'^ shift +(\d+) step (\d): flips.*\n((?:[0-9a-f]{8}[ \n]){16})', rd(p), re.M):
            sh, st = int(m[1]), int(m[2]); bits = [int(b) for w in m[3].split() for b in format(int(w, 16), '032b')]
            if 8 <= sh <= 14 and 1 in bits: rows.append((1 << (14 - sh), MOVE[st], bits, [i for i in range(bits.index(1) + 1, 512) if bits[i] != bits[i - 1]]))
        def fits(x):
            c = 0
            for per, mv, bits, chg in rows:
                if not all((i + x) % per == 0 and (i + x) // per % 8 in mv for i in chg): continue
                s = [bits[i] for i in range(bits.index(1) + 1, 512) if (i + x) % per == 0 and (i + x) // per % 8 in mv]
                c += all(s[i] == 1 ^ s[i - 16] ^ s[i - 13] ^ s[i - 12] ^ s[i - 11] for i in range(16, len(s)))
            return c
        g = [fits(x) for x in range(512)]; ok += max(g); n += len(rows); few.append(g.count(max(g)))
    say(50, ok == n, f'{ok} of {n} rows, shift 8 to 14, one count a log; {min(few)} to {max(few)} counts of 512 do')
    # 1: what lands of N halfwords
    v = [(int(m[2]), int(m[1])) for p in logs('spu-fifo') for m in re.finditer(r'^  STOPPED +(?:N= *)?\S* *landed +(\d+) of +(\d+)', rd(p), re.M)]
    say(1, all(l == min(32, n) for n, l in v) and len(v) > 100, f'{len(v)} trials, landed = min(32, N)')
    # 2: written while manual write is on
    v = [int(m[1]) for p in logs('spu-fifo') for m in re.finditer(r'^  (?:RUNNING|SLOW) +\d+ +landed +(\d+) of', rd(p), re.M)]
    say(2, set(v) == {0}, f'{len(v)} trials, landed {sorted(set(v))}')
    # 23: the ring index of the first sound against the time of the Key On store
    A = B = 0; lo, hi = [], []; odd = 0
    for p in logs('spu-latch', no='void-after'):
        for half in rd(p).split('bit 11 -> ')[1:]:
            r = [(int(m[1]), int(m[2])) for m in re.finditer(r'^  D +\d+: +(\d+) +\d+ +onset +(\d+)', half, re.M)]
            if not r: continue
            if {o for _, o in r} == {9}: B += 1
            elif {o for _, o in r} == {8, 10} and [o for _, o in r] == sorted(o for _, o in r): A += 1; lo.append(max(c for c, o in r if o == 8)); hi.append(min(c for c, o in r if o == 10))
            else: odd += 1
    say(23, odd == 0, f'{A} halves of class A (8 up to {min(lo)}, 10 from {max(hi)}), {B} of class B (9 throughout), {odd} others')
    # 59: one eighth a sample: two answers in a row in the Rep8 rows are 8 holds apart
    gap = collections.Counter()
    for p in logs('spu-capfrac'):
        k = [int(m[1]) for m in re.finditer(r'^F 5 (\d+) 1 ', rd(p), re.M)]
        for a, b in zip(k, k[1:]): gap[b - a] += 1
    say(59, gap and gap.most_common(1)[0][0] == 8, f'Rep8 holds between two answers of the ring: {dict(gap)}')
    # 8: the tail of a DMA write
    K = collections.defaultdict(list)
    for p in logs('spu-dma'):
        for m in re.finditer(r'^  k= *(\d+):(.*)$', rd(p), re.M): K[int(m[1])] += [int(x) for x in re.findall(r'(\d+) of 32', m[2])]
    say(8, max(K[0]) <= 8 and min(K[1600]) == 32, ', '.join(f'{k}: {min(a)}-{max(a)}' for k, a in sorted(K.items())))
    # 12: SPUSTAT's refresh
    K = collections.defaultdict(list)
    for p in logs('spu-busy'):
        for m in re.finditer(r'^  N= *\d+ D= *(\d+) +(\d+) ', rd(p), re.M): K[int(m[1])].append(int(m[2]))
    say(12, max(K[576]) < 160 and min(K[672]) > 760, ', '.join(f'{k}: {min(a)}-{max(a)}' for k, a in sorted(K.items())))
    # 42: where a negative level stops
    bad = n = 0
    for p in logs('spu-exp-neg'):
        rate = None
        for l in rd(p).split('\n'):
            m = re.search(r'sweep f0(\w\w) ', l)
            if 'sweep' in l: rate = int(m[1], 16) if m else None
            m = re.search(r'pre (\w{4}) -> (\w{4})', l)
            if m and rate is not None:
                a = -s16(int(m[1], 16)); s = (8 - (rate & 3)) << max(0, 11 - (rate >> 2))
                while (s * a) >> 15: a -= (s * a) >> 15
                n += 1; bad += a != -s16(int(m[2], 16))
    say(42, bad == 0, f'{n - bad} of {n} stops by stepping (S*|level|)>>15')
    # 53: zeros between the old and the new sound
    z = []
    for p in logs('spu-konhist4'):
        for m in re.finditer(r'^H \d+ \d+ \d+ \d+ : (.*)$', rd(p), re.M): z.append(max(len(x.split()) for x in re.findall(r'(?:0000 ?)+', m[1])))
    say(53, set(z) == {5}, f'{len(z)} restarts, longest run of zeros {sorted(set(z))}')
    # 56: the two windows
    W = collections.defaultdict(list)
    for p in logs('spu-irqarm'):
        for m in re.finditer(r'^A (\d) (\d+) (\d+) (\d+) (\d+)', rd(p), re.M):
            a, tw, te, _, hi = map(int, m.groups()); W[a, bool(hi) and hi - te < 800].append((te - tw) / 768)
    for a in (0, 1):
        lo, hi = min(W[a, True]), max(W[a, True]); say(56, not any(lo < x < hi for x in W[a, False]), f'address {a}: at once from {lo:.1f} to {hi:.1f} samples, no miss inside')
    # 57: the ring's speed
    K = collections.defaultdict(list)
    for p in logs('spu-capstep'):
        for m in re.finditer(r'^C (\w{4}) (\d+) : (\d+)\+(\d+), (\d+)\+(\d+)', rd(p), re.M):
            N = int(m[2]); lost = (int(m[3]) + int(m[5]) - 1024 + (int(m[4]) + int(m[6])) / 768) % 512
            sp = 1 - lost / N; old = short(p) in ('1000', '1001'); K[m[1].lower(), old].append(min((sp + k * 512 / N for k in range(-1, 6)), key=lambda x: abs(x - round(x * 8) / 8) + (0 if -0.1 < x < 4.1 else 9)))
    say(57, abs(sum(K['0008', False]) / len(K['0008', False]) - .25) < .02, ' '.join(f'{t}{"(old)" if o else ""} {sum(a) / len(a):.2f}' for (t, o), a in sorted(K.items())))
    # 63: 1008h with a work area at 7F000h
    K = collections.Counter()
    for p in logs('spu-mbase'):
        t = rd(p); a = re.search(r'^A 01008 (-?\d+)', t, re.M)
        if a and int(a[1]) >= 0: continue
        for m in re.finditer(r'^[DE] 01008 (\d+) (\d+)', t, re.M): K[int(m[2]) - int(m[1])] += 1
    say(63, set(K) <= {4095, 4096, 4097} and len(K) > 0, f'1008h fires every {dict(K)} samples')
    # 67: the read over a full FIFO
    K = []; one = 0
    for p in logs('spu-fifo4'):
        for m in re.finditer(r'^R \w+ (\d+) \d+ : gap (\d+) : read 1 ([^|]*)\|', rd(p), re.M):
            q = re.match(r'0@0\+(\d+) (\d+)=(\w+)\*(\d+) 32@(\d+)\+480', m[3].strip())
            if q: K.append((int(m[2]), int(q[1]))); one += int(q[5]) != int(q[1])
            elif int(m[1]) < 32 and not m[3].strip() == '0@0+512': one += 100
    K.sort(); say(67, one < 9 and all(b[1] >= a[1] - 2 for a, b in zip(K, K[1:])), f'{len(K)} late reads, wait {K[0][0]} -> {K[0][1]} good, wait {K[-1][0]} -> {K[-1][1]} good; {one} that go on one off')
    # 69: cycles from block to block
    for t in ('spu-readtime-c891b5e5', 'spu-writetime-7736fb78'):
        K = collections.defaultdict(list)
        for p in logs(t):
            k = None
            for l in rd(p).split('\n'):
                m = re.match(r'R \d+ (\w) (\d+)', l)
                if m: k = m[1] + m[2]
                elif l.startswith('B ') and k:
                    v = [int(x.split(':')[0]) for x in l.split()[2:]]
                    if len(v) > 12: K[k].append((v[-1] - v[4]) / (len(v) - 5))
        a = {k: sum(v) / len(v) for k, v in K.items()}; say(69, 1105 < a['U16'] < 1113 and 1149 < a['S16'] < 1157, t[:13] + ' ' + ' '.join(f'{k} {x:.0f}' for k, x in sorted(a.items())))
