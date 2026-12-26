# A second reader of the logs: shares no code with engine.js / calc.js. Computes numbers of the page from the raw logs and looks for them in the finding's text.
import re, glob, sys, os
R = os.environ.get('PS1_CONSOLE_TESTS', os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')).replace('\\', '/')
page = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'io.md'), encoding='utf8').read()
part = {m.group(1): m.group(2) for m in re.finditer(r'^### (\d+)\. (.*?)(?=^###? |\Z)', page, re.M | re.S)}
bad = n = 0
def rd(p): return open(p, encoding='utf8', errors='replace').read()
def fl(pat): return sorted(p.replace('\\', '/') for p in glob.glob(R + '/' + pat, recursive=True))
def say(f, what, *vals):
    global bad, n
    for v in vals:
        n += 1; v = v if isinstance(v, str) else int(v * 100 + .5) / 100; s = v if isinstance(v, str) else ('{:,.%df}' % (0 if abs(v - round(v)) < .005 else 2)).format(v)
        ok = re.search(r'(?<![\d,.])' + re.escape(s) + r'(?![\d]|,\d)', part[f]) is not None
        if not ok: bad += 1; print('NOT ON THE PAGE', f, what, s)
def sect(t, head):  # the block of lines that begins with head, up to the next line without indent
    m = re.search(r'^' + head + r'.*\n((?:[ \t]+.*\n)+)', t, re.M); return m.group(1) if m else ''
allsect = lambda t, head: ''.join(m.group(1) for m in re.finditer(r'^' + head + r'.*\n((?:[ \t]+.*\n)+)', t, re.M))
# 1 receive flag
v = [int(x) for p in fl('consoles/**/ack-per-device*.txt') for b in re.findall(r'byte +[1-4] .*?RX \+ *(\d+)\.\. *(\d+)', rd(p)) for x in b]
say('1', 'flag', min(v), max(v))
# 2 places of /ACK: digital pad and DualShock
def bins(p, b):
    m = re.search(r'^/ACK byte %d:.*\n((?:  .*\n)+)' % b, rd(p), re.M); return [(int(a), int(c)) for a, c in re.findall(r'(\d+):(\d+)', m.group(1))]
for pat in ['consoles/SCPH-101/2026-11-12*/pad-ack-hist-S*.txt', 'consoles/SCPH-1001/2026-12*/pad-ack-hist-[rS]*.txt']:
    for b in range(1, 5):
        lo, hi = [], []
        for p in fl(pat):
            B = bins(p, b); t = sum(c for _, c in B); B = [x for x in B if min(abs(x[0] - y[0]) for y in B if y is not x) <= 40 or x[1] > 0.03 * t]; lo.append(min(a for a, _ in B)); hi.append(max(a for a, _ in B) + 7)
        say('2', pat[9:18] + ' byte %d' % b, min(lo), max(hi))
ds = [p for d in ('08-dualshock', '08-spread', '12-padack', '12-siodma') for p in fl('consoles/SCPH-5501/unit-2/2026-11-%s/pad-ack-hist-S*.txt' % d)]
for b, cut in ((1, 1680), (2, 1700), (3, 1650), (4, 1620)):
    E = [bins(p, b) for p in ds]; early = [[x for x in B if 1470 < x[0] < cut and not (b == 1 and x[0] < 1552)] for B in E]  # strays in front of byte 1's first place aren't in it
    sh = [100 * sum(c for _, c in e) / sum(c for _, c in B) for e, B in zip(early, E)]
    say('2', 'DualShock share %d' % b, '%.0f to %.0f%%' % (min(sh), max(sh)))
# 3 pulses
for con, who in (('SCPH-101', 'port 1 card'), ('SCPH-101', 'port 1 controller'), ('SCPH-7001', 'port 1 card'), ('SCPH-5501/unit-2', 'port 1 card'), ('SCPH-5501/unit-2', 'port 1 controller'), ('SCPH-5501/unit-2', 'port 2 controller'), ('SCPH-7001', 'port 1 controller')):
    a, z = [], []
    for p in fl('consoles/%s/**/pad-ack-slide*.txt' % con):
        for m in re.finditer(r'all low to N=(\d+),.*?none from N=(\d+)', allsect(rd(p), who)): a.append(int(m.group(1))); z.append(int(m.group(2)))
    say('3', con + who, min(a), max(z), max(z) + 11)
# 20 and 4 the sector fetch
def fetch(pat, port, byte): return [int(x) for p in fl(pat) for x in sum(re.findall(r'byte +%d .*?/ACK \+ *(\d+)\.\. *(\d+)' % byte, allsect(rd(p), 'port %d, frame' % port)), ())]
for pat, port in (('consoles/SCPH-5501/unit-2/2026-11-08-cardfetch2/*.txt', 1), ('consoles/SCPH-5501/unit-2/2026-11-08-cardfetch2/*.txt', 2), ('consoles/SCPH-1000/**/card-fetch2*.txt', 1), ('consoles/SCPH-7501/**/card-fetch2*.txt', 1), ('consoles/SCPH-7502/**/card-fetch2*.txt', 2), ('consoles/SCPH-101/2026-12*/card-fetch2*.txt', 2)):
    for b in (7, 8): x = fetch(pat, port, b); say('20', pat + str(port), min(x), max(x))
x = fetch('consoles/SCPH-5501/unit-2/2026-11-08-cardfetch2/*.txt', 1, 2); say('4', 'byte 2', min(x), max(x))
# 21 Get ID
m1 = lambda p, port, c: [int(x) for x in re.findall(r'byte +2 .*?mean (\d+)', sect(rd(p), r'port %d, %s' % (port, c)))]
S = [p for p in fl('consoles/SCPH-1001/2026*/card-getid*.txt')]; v = sum([m1(p, 1, '53h') for p in S], []); w = sum([m1(p, 1, '52h') for p in S], []); say('21', '1001', min(v), max(v), min(w), max(w))
O = [p for p in fl('consoles/**/card-getid*.txt') if re.search(r'SCPH-(1000|101|7001|7502)/|5501/unit-2|9001/2026-12-25', p)]; v = sum([m1(p, 1, '53h') for p in O], []); w = sum([m1(p, 1, '52h') for p in O], []); say('21', 'others', min(v), max(v), min(w), max(w))
# 22 busy time
t = rd(fl('consoles/SCPH-1001/2026-12-17-card-busy-r2/card-busy*.txt')[0]); no = [int(x) for x in re.findall(r'(\d+):-', t)]; yes = [int(x) for x in re.findall(r'(\d+):A', t)]
n += 1; bad += max(no) > min(yes); say('22', 'busy', max(no), min(yes))
# 24 port reset
for sec, want in (('port 1 card', 16), ('port 1 pad', 0)):
    for p in fl('consoles/**/sio-joyreset*.txt'):
        for row in ('rx\\+0', 'rx\\+60'):
            for m in re.finditer(r'^ +%s +\d+ / +\d+ +\d+ +(\d+) ' % row, allsect(rd(p), sec), re.M): n += 1; bad += int(m.group(1)) != want
# 26 parity
for p in fl('consoles/**/sio0-parity1*.txt'):
    for k, want in (('E', 0), ('O', 8)): n += 1; bad += (int(re.search(r'SIO0 %s b1 tx=01 rx=FF S=(\w+)' % k, rd(p)).group(1), 16) & 8) != want
# 28 the digital pad's /ACK less the flag
G = fl('consoles/SCPH-101/2026-11-12*/pad-ack-gap*.txt')
for g in (17, 34, 102, 119, 272, 680):
    for b in (1, 2, 3): d = [float(re.search(r'^  G +%d /ACK +(.*)$' % g, rd(p), re.M).group(1).split()[b]) - float(re.search(r'^  G +%d RX +(.*)$' % g, rd(p), re.M).group(1).split()[b]) for p in G]; say('28', 'gap %d byte %d' % (g, b + 1), sum(d) / len(d))
# 9 SIO1
L = [rd(p) for p in fl('consoles/SCPH-9001/2026-10-12-*/sio1-loopback*.txt')]
for nm in ('8N1 MUL16 BAUD 0024h', '8N1 MUL64', '5N1'): v = [int(x) for t in L for x in re.findall(r'^  %s.*?SR\.0 +(\d+)' % nm, t, re.M)]; say('9', nm, min(v), max(v))
v = [int(x) for t in L for x in re.findall(r'after BAUD +SR\.0 +(\d+)', t)]; say('9', 'start', min(v), max(v))
# 31 the restart
T = R + '/two-consoles/'; v = [int(x) for p in glob.glob(T + '*transfer2*/*.txt') for m in re.findall(r'^RTS raised.*?SR\.1: (.*)$', rd(p), re.M) for x in m.split()]; say('31', 'restart', max(v))
v = [int(x) for p in glob.glob(T + '*transfer2*/*.txt') for m in re.findall(r"^waits that.*cycles: (.*)$", rd(p), re.M) for x in m.split()]; say('31', 'CTS', min(v), max(v))
# 30 the sampling point, programmed from the page's sentences only
def rx(bits, L, B, s):
    line = lambda x: 0 if x < L else (1 if x >= (bits + 1) * L else int(x // L) % 2)
    v = sum(line(s + k * B) << (k - 1) for k in range(1, bits + 1)); return '%02X%s' % (v, '.' if line(s + (bits + 1) * B) else 'F')
for T2, B, lo, hi in (('sample', 288, 126, 144), ('sample64', 320, 155, 160)):
    for p in glob.glob(T + '2026-11-07-%s*/sio1-%s-S*.txt' % (T2, T2)):
        if re.search(r'-%s(-swap)?$' % T2, os.path.dirname(p)) is None: continue
        ok = tot = mid = 0
        for m in re.finditer(r'^n(\d) m *[+-]?\d+ L(\d+): +8: (.*)$', rd(p), re.M):
            C = {rx(int(m.group(1)), int(m.group(2)), B, lo + i / 4) for i in range(4 * (hi - lo) + 1)}
            for b in m.group(3).split(): tot += 1; ok += b in C; mid += b == rx(int(m.group(1)), int(m.group(2)), B, hi)
        if tot: say('30', p[-40:], ok, mid, tot)
# 30 the next start, programmed from the page's sentences only: every first sample the text allows, followed through a stream
def levels(sent, mode, L):  # [(level, from, to)] of bytes back to back
    out = []; x = 0.0
    for b in sent:
        d = [b >> k & 1 for k in range(5 + (mode >> 2 & 3))]; c = [(0, 1)] + [(v, 1) for v in d]
        if mode & 16: c.append(((sum(d) + (0 if mode & 32 else 1)) % 2, 1))
        c.append((1, {1: 1, 2: 1.5, 3: 2}[mode >> 6]))
        for v, w in c: out.append((v, x, x + w * L)); x += w * L
    return out
def walk(W, bit, tick, mode, want, ticks):  # want(i, byte, flags) says whether place i of the log can be this
    starts = [a for i, (v, a, b) in enumerate(W) if not v and (i == 0 or W[i - 1][0])]
    lv = lambda x: next((v for v, a, b in W if a <= x < b), 1); nxt = lambda x: next((a for a in starts if a >= x), None)
    early = [bit / 2 - tick + tick * k / 20 for k in range(21)]; nb = 5 + (mode >> 2 & 3); P = {s + starts[0] for s in early}; i = 0
    while P:
        Q = set()
        for c in P:
            d = [lv(c + bit * k) for k in range(1, nb + 1)]; e = c + bit * (nb + 1); f = ''
            if mode & 16: f = 'P' if (sum(d) + lv(e)) % 2 != (0 if mode & 32 else 1) else ''; e += bit
            f += '' if lv(e) else 'F'
            if want(i, sum(v << k for k, v in enumerate(d)), f): Q.add(e)
        if not Q: return i
        i += 1
        if want(i, None, None): return i
        P = set()
        for e in Q:
            t = e + ticks * tick
            if not lv(t):
                c = t + (bit // tick // 2 - 1) * tick  # 7 ticks at factor 16, 31 at factor 64
                if not lv(c): P.add(c); continue
                t = c
            if nxt(t) is not None: P |= {nxt(t) + s for s in early}
    return i
SENT = [0, 255, 0x55, 0xaa, 15, 240, 1, 128, 127, 254, 0x33, 0xcc, 0x81, 0x7e, 0x3c, 0xc3]; clk = {'7501': -36e-6, '5501': 36e-6}
import json
for w, page in ((2, (515, 173)), (1, (339, 157)), (3, (460, 153)), (0, (266, 154))):
    got = [0, 0]
    for p in glob.glob(T + '2026-11-07-rates*/sio1-rates-S*.txt'):
        for m in re.finditer(r'^row +\d+ +(\w\w)/(\d+) -> (\w\w)/18: +\d+: (.*)$', rd(p), re.M):
            log = m.group(4).split(); got[0] += walk(levels(SENT, int(m.group(1), 16), 16 * int(m.group(2)) * (1 + clk[p[-8:-4]])), 288, 18, int(m.group(3), 16), lambda i, v, f: i == len(log) if v is None else i < len(log) and '%02X%s' % (v, f or '.') == log[i], w)
    for p in fl('consoles/SCPH-1001/2026-11-2*-sio1stim-r[23]/sio1-stim-runner.txt') + fl('consoles/SCPH-1001/2026-11-25-sio1stim-ratesweep/sw*-runner.txt'):
        q = os.path.join(os.path.dirname(p), 'stim.json') if 'sio1-stim' in os.path.basename(p) else p.replace('-runner.txt', '-stim.json')
        e = json.load(open(q))['edges']; W = [(x['levels'] & 1, x['t_us'] * 33.8688, (e[i + 1]['t_us'] if i + 1 < len(e) else 1e9) * 33.8688) for i, x in enumerate(e)]
        log = [(int(b, 16), int(s, 16) >> 5 & 1) for s, b in re.findall(r'^E \d+ (\w+) r (\w\w)', rd(p), re.M)]
        got[1] += walk(W, 288, 18, 0x4e, lambda i, v, f: i == len(log) if v is None else i < len(log) and v == log[i][0] and (i > 0 and log[i - 1][1] == 1 or log[i][1] == ('F' in f)), w)
    print('30 wait', w, 'sio1-rates', got[0], 'of 515, sio1-stim', got[1], 'of 173'); say('30', 'wait %d' % w, *(['515 of 515', '173 of 173'] if w == 2 and got == [515, 173] else got)); n += 2; bad += got != list(page)
# 15 the timer field
f = [int(x, 16) >> 11 for m in re.findall(r'^N +\d+: STAT (\w+) .*?after (\w+)', rd(glob.glob(T + '2026-11-07-cannon/*7501.txt')[0]), re.M) for x in m]; say('15', 'BAUD 18', min(f), max(f), len(f))
# 33 overrun
t = rd(glob.glob(T + '2026-11-07-cannon/*7501.txt')[0]); k = 0
for i, m in enumerate(re.finditer(r'^N +(\d+): STAT (\w+) -> got +\d+: ([0-9a-f ]+)\|', t, re.M)):
    N = int(m.group(1)); sent = [10 * i + 1 + j for j in range(N)]; got = [int(x, 16) for x in m.group(3).split()]; n += 1; bad += got != (sent if N <= 8 else sent[:7] + sent[-1:]); n += 1; bad += bool(int(m.group(2), 16) & 16) != (N > 8)
print(n, 'numbers compared,', bad, 'wrong')
