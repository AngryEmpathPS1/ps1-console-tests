# A second look at the findings that matter most, with no code of the build: plain reading of the public logs.
import glob,re,collections,os
R=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','consoles','').replace('\\','/')
def L(t): return [(p.replace('\\','/')[len(R):],open(p,encoding='latin1').read().replace('\r','')) for p in sorted(glob.glob(R+'**/'+t+'-*.txt',recursive=True))]
c=collections.Counter()
for p,t in L('dma-tie24p'):
    for m in re.finditer(r'^P (\d) (\S) (\d) (\d) (\d) \d+ : (\d+) (\d+)((?: f\d+)*)',t,re.M):
        n2,n4=int(m[4]),int(m[5]); f=[int(x) for x in re.findall(r'f(\d+)',m[8])]
        a=int(m[6]) if n2==1 else f.pop(0)-16
        b=int(m[7]) if n4==1 else f.pop(0)-109
        want=int(m[2]) if m[2] in '24' else 6-int(m[3]); c['D42 tie24p',(2 if a<b else 4)==want]+=1
for p,t in L('dma-tie6'):
    for m in re.finditer(r'^W (\d)(\d) pr (\S+) last (\d) N (\d+): (\S+)',t,re.M):
        w=dict(a=m[1],b=m[2]).get(m[6]); want={'a>b':m[1],'b>a':m[2]}.get(m[3]) or (m[2] if m[4]==m[1] else m[1]); c['D42 tie6',w==want]+=1
# D44: every timer read of the single-channel rows, from the rule's sentences
for p,t in L('mdec-dma01'):
    for m in re.finditer(r'^G (in|out|tab) [CP] \S+ bs (\d+)/(\d+) T: (.*)$',t,re.M):
        W=int(m[2] if m[1]!='out' else m[3]); n=32//W if m[1]!='out' else 1; P=[tuple(map(int,x.split(':'))) for x in m[4].split() if re.match(r'\d+:\d+$',x)]
        T={}; step=1
        for i,(k,v) in enumerate(P):
            if k-1 in T: step=v-T[k-1]
            T[k]=v
            for j in range(k+1,P[i+1][0] if i+1<len(P) else 128): T[j]=T[j-1]+step
        ends=[W+23+i*(W+8) for i in range(n)]
        for k,v in T.items():
            e=[x for x in ends if x-W-21<=k<=x-16]; c['D44',(e[0] if e else k+16)==v]+=1
for p,t in L('dma-dicr-ack'): c['D51',bool(re.search(r'^3 .*DICR c4c40000  I_STAT.3 0',t,re.M)) and bool(re.search(r'^8a .*DICR 40440000  I_STAT.3 0',t,re.M))]+=1
for p,t in L('dma_chopping'):
    for m in re.finditer(r'dmaWindow: +(\d+) words, cpuWindow: +(\d+) clks \.\.\. took +(\d+)',t):
        w,q,v=map(int,m.groups()); n=2048//w
        if n*(w+q+6)>125000 or w>16: continue
        c['D48',5.5<v/n-w-q<8]+=1
for p,t in L('mdec-reset2'):
    rows=[l.split() for l in t.split('\n') if re.match(r'^ *\d+  \w{8}  \w{8}  \w{8}  \w{8}  \w{8}$',l)]
    for x in rows:
        c['M49',(x[3]=='b004001f')==(int(x[0])>=6)]+=1
for k,v in sorted(c.items(),key=str): print(k,v)
