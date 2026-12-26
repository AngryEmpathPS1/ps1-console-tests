# A second reading of finding 53, written from its sentences alone (not from cputime.js): the eleven rules, warm code, against pair-warm and pair-dep.
# python recheck_warm.py [checkout]      prints exact cells of all
import sys, glob, re, os
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..')
LEN = {'io': 4, 'ram': 6, 'spu': 19}
GAP = {'ram': {'st': 5, 'sio': 4, 'ram': 6, 'io': 6, 'spu': 6}, 'io': {'st': 2, 'sio': 2, 'ram': 4, 'io': 4, 'spu': 4}, 'spu': {'st': 17, 'sio': 19, 'ram': 19, 'io': 19, 'spu': 21}, 'sio': {k: 2 for k in ('st', 'sio', 'ram', 'io', 'spu')}}
class I:
    def __init__(s, kind, names=(), target=None, writes=None, row=None, block=None, lat=0): s.kind, s.names, s.target, s.writes, s.row, s.block, s.lat = kind, names, target, writes, row, block, lat
nop = I('alu')
def load(kind, reg, block): return I(kind, (reg,), target=reg, block=block)
def run(P):
    """-> cycles between the starts of the first and the last read"""
    begun = {}                       # kind -> last start on the bus
    queue = []; block = None         # block: [row, last join, start, end]
    read = None                      # the last load: dict(i, start, end, held)
    t = 0; i = 0; asked = None; ready = -1; busy = None; first = last = None; early = None; sio_after = -99
    waiting = None
    def free(kind, t): return all(t >= begun[a] + GAP[a][kind] for a in begun if kind in GAP[a])
    while i < len(P) or waiting is not None:
        ins = P[i] if i < len(P) else None; ok = ins is not None; stall = False
        isload = ins is not None and ins.kind in LEN; ismem = ins is not None and (isload or ins.kind in ('st', 'sio', 'pad', 'padst'))
        if ins is not None and read is not None:
            k = i - read['i']; e = read['end']; names = ins.names and read['reg'] in ins.names
            if ismem and (e is None or t < e):                                   # rule 3
                ok = False
                if k == 1: read['held'] = True
            elif ismem and k == 1:
                nxt = P[i + 1] if i + 1 < len(P) else None
                if t < e + (1 if names or (nxt is not None and read['reg'] in nxt.names) else 0): ok = False
            if not ismem and k == 1 and ins.writes == read['reg'] and (e is None or t < e + 1): ok = False; stall = True   # rule 6
            if k > 1 and ins.writes == read['reg'] and (e is None or t < e + 2): ok = False; stall = True
            if k > 1 and names and (e is None or t < e + (2 if k == 2 or read['held'] else 3)): ok = False; stall = True     # rule 5
        if read is not None and read['end'] is not None and read['end'] <= t < read['end'] + 2:                           # rule 4
            if t == read['end']: read['pass'] = i - read['i'] <= 1
            if not read['pass']: ok = False
        if stall and busy is not None and i == busy + 1: ready += 1                                                        # rule 7
        if ins is not None and ins.kind == 'mf' and t < ready:
            if t == ready - 1 and early != i: pass
            else: ok = False; early = i
        def drain(t):
            nonlocal block, waiting
            if not queue or t < queue[0][1]: return
            s, req = queue[0]
            if not free(s.kind, t): return
            live = block is not None and t < block[3]
            joins = s.kind == 'st' and live and s.row == block[0] and begun.get('sio', -99) <= block[1] and (req <= block[1] + 2 or req < block[3] - 3)
            if waiting is not None:                                                                                       # rule 10
                if waiting[1] < req: return
                own = any(q.block == waiting[0].block for q, _ in queue)
                if not joins and waiting[0].kind == 'ram' and len(queue) < 4 and not own: return
            if s.kind == 'sio':
                if block is None or t >= block[3] - 3: begun['sio'] = t; queue.pop(0)
                return
            if block is not None and t < block[1] + 2: return
            if joins: block = [block[0], t, block[2], block[3] + 2]; queue.pop(0)
            elif not live or t >= block[3] - 3: s0 = block[3] if live else t; block = [s.row, t, s0, s0 + 6]; queue.pop(0)
        def may(l, t): return free(l.kind, t) and not any(q.block == l.block for q, _ in queue) and (block is None or t >= block[3] - (0 if l.kind == 'ram' else 3))
        def start(l, idx, t):
            nonlocal first, last
            begun[l.kind] = t; read['end'] = t + LEN[l.kind]
            if l.block == 'T2': first = t if first is None else first; last = t
        if waiting is not None and len(queue) >= 4 and block is not None and block[3] - 3 <= t < block[3]: drain(t)
        if waiting is not None and may(waiting[0], t): start(waiting[0], None, t); waiting = None
        goes = ok and isload and queue and not any(q.block == ins.block for q, _ in queue) and (queue[0][0].kind == 'sio' or (block is not None and block[3] - 3 <= t < block[3]) or t == begun.get('sio', -99) + 2)
        if not goes: drain(t)
        if ok and ins.kind in ('st', 'sio', 'padst') and len(queue) >= 4: ok = False                                       # rule 8
        if ok:
            if ins.kind in ('st', 'sio'): queue.append((ins, t))
            if isload:
                read = {'i': i, 'end': None, 'held': False, 'reg': ins.target, 'pass': True}
                if may(ins, t): start(ins, i, t)
                else: waiting = (ins, t)
            if ins.kind == 'mul': ready = t + ins.lat; busy = i
            i += 1
        drain(t); t += 1
        if t > 5000: return None
    return last - first
def kind16(k, r):
    st = lambda a: I('st', (8,), row=a >> 10, block=a >> 6); ld = lambda a: load('ram', r, a >> 6)
    return [nop, st(0x40), st(0x44), st(0x440), st(0x8040), st(0x40), I('padst', (8,)), I('sio', (), block='T2'), ld(0x80), ld(0x8080), ld(0x81), I('pad', (r,), target=r), load('io', r, 'IS'), load('spu', r, 'SP'), I('mul', (8, 9), lat=7), I('mf', (), writes=13)][k]
def dep8(k):
    r = 12; return [nop, I('alu', (12,), writes=13), load('ram', r, 2), load('io', r, 'IS'), load('spu', r, 'SP'), I('pad', (r,), target=r), I('st', (12,), row=0, block=1), I('mul', (8, 9), lat=7)][k]   # the test's source: multu t0, t1
if __name__ == '__main__':
    for test, kinds, n in (('pair-warm', kind16, 16), ('pair-dep', None, 8)):
        f = sorted(glob.glob(ROOT + '/consoles/SCPH-7001/*/' + test + '-*.txt'))[0]; pair = None; cells = exact = near = 0; memo = {}
        for L in open(f, encoding='utf-8', errors='replace'):
            m = re.match(r'P (\d+) (\d+)\s*$', L)
            if m: pair = (int(m[1]), int(m[2])); continue
            v = L.split()
            if not v or v[0] != 'A' or pair is None or len(v) != 10 or max(pair) >= n: continue
            a, b = int(v[1]), int(v[2])
            for c in range(7):
                X, Y = (kinds(pair[0], 12), kinds(pair[1], 13)) if kinds else (dep8(pair[0]), dep8(pair[1]))
                says = run([load('io', 2, 'T2')] + [nop] * a + [X] + [nop] * b + [Y] + [nop] * c + [load('io', 3, 'T2'), nop, nop, nop]); cells += 1; exact += says == int(v[3 + c]); near += says is not None and abs(says - int(v[3 + c])) < 2
        print(test, os.path.basename(f), exact, 'exact,', near, 'within one, of', cells)
