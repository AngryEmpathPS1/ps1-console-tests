# A second reading of 15 findings, sharing no code with engine.js / calc.js: other regular expressions, its own rules, straight from the logs.
# python recheck15.py [checkout]     each line: finding, what was read, and OK when the page (../cpu.md) says the same
import sys, os, re, statistics as S
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'); HERE = os.path.dirname(os.path.abspath(__file__))
page = open(HERE + '/../cpu.md', encoding='utf-8').read(); find = {m[1]: m[0] for m in re.finditer(r'### (\d+)\. .*?(?=\n### |\n## |\Z)', page, re.S)}
files = {}
for d, _, fs in os.walk(ROOT + '/consoles'):
    for f in fs:
        m = re.match(r'(.+?)-(?:runner|SCPH-\d+(?:-u\d)?)(?:-[\w]+)?\.txt$', f)
        if m: files.setdefault(m[1], []).append(os.path.join(d, f))
def texts(t): return [open(p, encoding='utf-8', errors='replace').read() for p in sorted(files[t])]
bad = 0
def say(n, what, value, shown=None):
    global bad; shown = shown if shown is not None else (f'{value:,}' if isinstance(value, int) else f'{value:.2f}'); ok = shown in find[n]; bad += not ok; print(f'{n:>3} {what:<62} {shown:<12} {"OK" if ok else "NOT ON THE PAGE"}')
def cyc(t, pat): return S.median(float(m[1]) for x in texts(t) for m in re.finditer(pat + r'.*?->\s+(-?[\d.]+) (?:cycles|a )', x))
say('2', 'lw, nobody reads', cyc('load-use', r'no reader')); say('2', 'reader at k = 2', cyc('load-use', r'reader p=2')); say('2', 'reader at k = 4', cyc('load-use', r'reader p=4'))
v = [re.search(r'multu +FFFFF +x 3 +extra ([\d.]+)', x)[1] for x in texts('cpu-extras')]; say('7', 'multu FFFFFh waits', max(map(float, v)))
v = [re.search(r'mult +FFEFFFFF x 3 +extra ([\d.]+)', x)[1] for x in texts('cpu-extras')]; say('7', 'mult FFEFFFFFh waits', max(map(float, v)))
v = [re.search(r'multu +3 x 3, K = 0\.\.16: (.*)', x)[1].split() for x in texts('cpu-extras')]; say('8', 'mflo 4 and 5 no-ops behind', 0, ', '.join('%g' % S.median(float(a[k]) for a in v) for k in (4, 5)))
v = [int(re.search(r'N=128 +cold +(\d+)\.\.', x)[1]) for x in texts('line-fill2')]; say('11', '128 cold lines', int(S.median(v)))
v = [re.search(r'sw, K = 0 +(.*)', x)[1].split()[9] for x in texts('wb-drain')]; say('16', 'ten stores', S.median(map(float, v)))
def often(t, lab): return {S.mode(re.search(r'^ *' + lab + r' +\d+\.\.\d+ +(.*)', x, re.M)[1].split()) for x in texts(t)}
say('18', 'read at A+32 / A+64', 0, '/'.join(sorted(often('ram-store-io6', 'CA32k0'))) if len(often('ram-store-io6', 'CA32k0')) == 1 else 'mixed'); say('18', 'read at A+64', 0, sorted(often('ram-store-io6', 'CA64k0'))[0])
# 24: the table, from its words
def table(L, d): return max(0, 5 + d) if d < 1 else 6 if d in (1, L + 1) else (10 - d % 2) if d <= L - 4 else 5 if d <= L else 0
for head, L in (('A  one store', 6), ('D  a two-word burst', 8), ('E  a four-word burst', 12)):
    best = 0; of = 0
    for x in texts('refresh-store'):
        i = x.index(head); nums = re.split(r'\s+', '\n'.join(x[i:].split('\n')[1:6]).strip())[:72]; rest = int(nums[-1]); pts = [(33 - k, int(n)) for k, n in enumerate(nums) if n.isdigit()]
        h = sum(n == rest + table(L, d) for d, n in pts); best = max(best, h); of = max(of, len(pts)); assert h == len(pts), 'a phase off the table'
    say('24', head + ' phases on the table', 0, f'{best} of {of}')
# 55: the sum, from its words (pair-unc's 16 kinds; cells of the SCPH-7001's log)
cost = {8: 4, 9: 4, 10: 4, 13: 15, **{k: 5 for k in range(1, 6)}}; row = {1: 0, 2: 0, 3: 1, 4: 32, 5: 0}; mem = set(range(1, 14)); after = {8: 1, 9: 1, 10: 1, 12: 2, 13: 2}
p = [q for q in files['pair-unc'] if 'SCPH-7001' in q][0]; pair = None; n = ok = 0
for L in open(p, encoding='utf-8'):
    w = L.split()
    if len(w) == 3 and w[0] == 'P': pair = int(w[1]), int(w[2])
    if len(w) == 10 and w[0] == 'A' and pair:
        a, b = int(w[1]), int(w[2])
        for c in range(7):
            seq = [12] + [0] * a + [pair[0]] + [0] * b + [pair[1]] + [0] * c + [12]; t = 6 * (len(seq) - 1) + sum(cost.get(k, 0) for k in seq[1:-1])
            t += sum(after.get(x, 0) for x, y in zip(seq, seq[1:]) if y in mem) - 3 * sum(x in row and y in row and row[x] == row[y] for x, y in zip(seq, seq[1:])); n += 1; ok += t == int(w[3 + c])
say('55', 'uncached pairs exact', ok); say('55', 'of', n)
# 59: one read alone, every width row of exp1-read (first of each four numbers: baseline taken off)
def length(ds, com, size):
    c0, c2, c3 = com & 15, com >> 8 & 15, com >> 12 & 15; r = ds >> 4 & 15; r = max(r, c3) if ds & 2048 else r; both = ds & 256 and ds & 1024
    g = (c0 - 1 if ds & 256 and c0 else 0) + (c2 if ds & 1024 else 0) + (1 if both and c0 else 0); return r + 5 + (max(1, size // (2 if ds & 4096 else 1)) - 1) * (r + 2 + g)
n = ok = 0
for x in texts('exp1-read'):
    for m in re.finditer(r'^[DE] ([\da-f]{8}) ([\da-f]{5}) : (.*)$', x, re.M):
        v = [int(q.split('+')[0]) for q in m[3].split()]
        for i, size in ((0, 1), (2, 2), (4, 4)): n += 1; ok += v[i] == length(int(m[1], 16), int(m[2], 16), size)
print('    finding 59, single reads by its formula:', ok, 'of', n); bad += ok != n
# 60: bus error or not
n = ok = 0
for x in texts('exp-window'):
    size = None; region = None
    for L in x.split('\n'):
        m = re.match(r'Expansion (\d), size (\w\w)h', L)
        if m: region, size = {'1': 0x1f000000, '2': 0x1f802000, '3': 0x1fa00000}[m[1]], 1 << int(m[2], 16); continue
        m = re.match(r'  (1f[\da-f]{6})  (.+)', L)
        if not L.strip(): size = None
        if size and m:
            for k, cell in enumerate(re.findall(r'BUSERR|(?<![\w+])(?:[\da-f]{8}|-)(?= )', m[2])): w = (1, 2, 4, 1)[k]; n += 1; ok += (cell == 'BUSERR') == (((int(m[1], 16) - region) // w) * w >= size)
say('60', 'accesses the window rule gets right, per log', ok // len(files['exp-window'])); bad += ok != n
maps = {re.sub(r'\s+', '', re.search(r'^W2 w=6 up (.*)$', x, re.M)[1]) for x in texts('ram-window2')}; assert len(maps) == 1; m = maps.pop(); say('61', 'map 6', 0, ' '.join('1' if m[i:i+4] == '0123' else '2' if m[i:i+4] == '4567' else 'F' if m[i:i+4] == 'ZZZZ' else '-' for i in range(0, 44, 4)))
v = {int(re.search(r'^S n 12 : (\d+)', x, re.M)[1]) - int(re.search(r'^S n 0 : (\d+)', x, re.M)[1]) for x in texts('rom-stores')}; assert v == {12 * 26}; print('    finding 62: twelve ROM stores cost 12 x 26 in all', len(files['rom-stores']), 'logs')
v = {k for x in texts('irq-unmask3') for m in re.finditer(r'^pass [12] W0: (.*)$', x, re.M) for k in [q.split(':')[1] for q in m[1].split()[5:15]]}; say('63', 'instructions after the store, 5 to 14 no-ops before', 0, '/'.join(sorted(v)))
v = {re.search(r'^IBLK 2w enter 1 +valid (\S+)', x, re.M)[1] for x in texts('icache-iblksz1')}; assert v == {'.VVV....'}; print('    finding 58: IBLKSZ 0, entered at word 1: words 1 to 3 in all', len(files['icache-iblksz1']), 'logs')
holds = {sum(1 << int(m[1]) for m in re.finditer(r'^ *(\d+) \S+ +entry \d +wrote .*holds', x, re.M)) for x in texts('sr-mask')}; say('50', 'bits of SR that hold', 0, '%08Xh' % holds.pop() if len(holds) == 1 else str(holds))
print('NOT AS ON THE PAGE:' if bad else 'all as on the page', bad or '')
