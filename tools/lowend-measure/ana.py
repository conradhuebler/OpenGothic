#!/usr/bin/env python3
# usage: ana.py dumpfile [binary] [--detail N]: aggregate live allocations by the first game frame of the stack
import sys,re,subprocess,collections,os
f=sys.argv[1]; binp=sys.argv[2] if len(sys.argv)>2 and not sys.argv[2].startswith('--') else os.path.dirname(os.path.abspath(__file__))+'/Gothic2Notr-lowend-meas'
detail=int(sys.argv[sys.argv.index('--detail')+1]) if '--detail' in sys.argv else 45
base=None; hi=None; recs=[]; tot={}
for l in open(f,errors='replace'):
    if l.startswith('MAPS') and base is None:
        m=re.match(r'MAPS ([0-9a-f]+)-',l); base=int(m.group(1),16)
    if l.startswith('MAPS') and 'Gothic2Notr' in l:
        hi=int(re.match(r'MAPS [0-9a-f]+-([0-9a-f]+)',l).group(1),16)
    if l.startswith(('TOTAL','PAGES','MALLINFO')): print(l.strip())
    if l.startswith('LIVE'):
        m=re.match(r'LIVE (?:(\S+) )?bytes=(\d+) (.*)bt=(.*)',l)
        recs.append((m.group(1) or 'heap',int(m.group(2)),m.group(3).strip(),[int(x,16) for x in m.group(4).split()]))
hi=max(hi or 0, base+0x20000000)
import bisect
st=[]
binpath=None
for l in open(f,errors='replace'):
    if l.startswith('MAPS') and 'Gothic2Notr' in l: binpath=l.split()[-1]; break
symf=binpath+'.syms'
if not os.path.exists(symf):
    o=subprocess.run(['nm','-C','--defined-only','-n',binpath],capture_output=True,text=True).stdout
    open(symf,'w').write('\n'.join(x for x in o.split('\n') if re.search(r' [tTwW] ',x)))
for l in open(symf,errors='replace'):
    p=l.split(' ',2)
    if len(p)==3: st.append((int(p[0],16),p[2].strip()))
sa=[x[0] for x in st]
sym={}
for r in recs:
    for a in r[3]:
        if base<=a<hi and a not in sym:
            i=bisect.bisect_right(sa,a-base-1)-1
            sym[a]=(st[i][1] if i>=0 else '??','')
skip=re.compile(r'^(std::|Tempest::|operator new|__gnu|void std::|zenkit::|MemStat|bt[A-Z]|__|_M_|malloc|calloc|realloc|\?\?)|lib/Tempest|/usr/include|memstat')
agg=collections.defaultdict(lambda:[0,0,''])
for cat,size,info,bt in recs:
    names=[]
    for a in bt:
        if a in sym:
            fn,loc=sym[a]
            if skip.search(fn) or 'lib/Tempest' in loc or '/usr/' in loc or 'lib/ZenKit' in loc or 'lib/bullet' in loc: continue
            names.append(re.sub(r'\(.*','',fn))
    if not names:
        k='(extern: driver/libs)' if not any(a in sym for a in bt) else '(engine libs) '+' < '.join(re.sub(r'\(.*','',sym[a][0]) for a in bt if a in sym)[:120]
    else: k=' < '.join(names[:3])
    e=agg[(cat,k)]; e[0]+=size; e[1]+=1; e[2]=info
bycat=collections.defaultdict(int)
for (c,k),v in agg.items(): bycat[c]+=v[0]
for c,v in sorted(bycat.items(),key=lambda x:-x[1]): print(f'CAT {c:22s} {v/2**20:9.1f} MiB (tracked large allocations)')
for (c,k),v in sorted(agg.items(),key=lambda x:-x[1][0])[:detail]:
    print(f'{v[0]/2**20:8.1f} MiB n={v[1]:5d} {c:18s} {k[:230]}  [{v[2]}]')
