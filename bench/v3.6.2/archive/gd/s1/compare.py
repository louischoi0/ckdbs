import json,os,collections,sys
H=os.path.expanduser('~/bench-runs/gd/')
runs=[('S0',H+'s0/sites.json'),('a',H+'s1/a/sites.json'),('head',H+'s1/head/sites.json')]
D={k:json.load(open(p)) for k,p in runs}
def key(c): return (c['cores'],c.get('n') or 0,c['shape'])
def short(s): return s.replace(' [ramp inlined]','').split('::')[-1]
cells={k:{key(c):c for c in d['cells']} for k,d in D.items()}
out=[]
out.append('## A. Frames a statement, by cell and commit\n')
out.append('| cores | rows | shape | S0 frames | S0 frame bytes | cut (a) frames | head frames | head frame bytes | S0 all allocations | head all allocations | head frees of frames on another thread |')
out.append('|---|---|---|---|---|---|---|---|---|---|---|')
def tot(c,kind=None):
    st=c['statements'] or 1
    s=[x for x in c['sites'] if kind is None or x['kind']==kind]
    return sum(x['allocs'] for x in s)/st, sum(x['allocs']*x['size'] for x in s)/st
for k in sorted(cells['S0'],key=lambda k:(k[0],k[1],k[2])):
    c0=cells['S0'][k]; 
    if c0['statements']==0: continue
    ca=cells['a'].get(k); ch=cells['head'][k]
    f0,b0=tot(c0,'frame'); fh,bh=tot(ch,'frame')
    fa='%.2f'%tot(ca,'frame')[0] if ca else 'not run'
    off=sum(x['frees_other'] for x in ch['sites'] if x['kind']=='frame')
    out.append(f"| {k[0]} | {k[1]:,} | `{k[2]}` | {f0:.2f} | {b0:,.0f} B | {fa} | {fh:.2f} | {bh:,.0f} B | {tot(c0)[0]:.2f} | {tot(ch)[0]:.2f} | {off} |")
out.append('\n## B. Frames by site, a statement, `cores = 1`, 1,000 rows\n')
out.append('| shape | coroutine | frame size S0 | frame size head | S0 / statement | cut (a) / statement | head / statement |')
out.append('|---|---|---|---|---|---|---|')
for k in sorted(cells['S0']):
    if k[0]!=1 or k[1]!=1000 or cells['S0'][k]['statements']==0: continue
    per={}
    for r in ('S0','a','head'):
        c=cells[r][k]
        for x in c['sites']:
            if x['kind']!='frame': continue
            e=per.setdefault(short(x['site']),{})
            e[r]=e.get(r,0)+x['allocs']/c['statements']; e[r+'sz']=x['size']
    for name,e in sorted(per.items(),key=lambda t:-t[1].get('S0',0)):
        g=lambda r:'%.3f'%e[r] if r in e else '0'
        z=lambda r:f"{e[r+'sz']:,} B" if r+'sz' in e else '-'
        out.append(f"| `{k[2]}` | `{name}` | {z('S0')} | {z('head')} | {g('S0')} | {g('a')} | {g('head')} |")
# histogram of frame allocations at head
out.append('\n## C. Frame allocations by coroutine over the 34 statement cells\n')
for r in ('S0','head'):
    agg=collections.Counter(); sz={}
    for c in cells[r].values():
        if c['statements']==0: continue
        for x in c['sites']:
            if x['kind']=='frame': agg[short(x['site'])]+=x['allocs']; sz[short(x['site'])]=x['size']
    T=sum(agg.values())
    out.append(f'\n{r}: {T:,} frame allocations\n')
    out.append('| coroutine | frame size | allocations | share |'); out.append('|---|---|---|---|')
    for n,v in agg.most_common(): out.append(f'| `{n}` | {sz[n]:,} B | {v:,} | {100*v/T:.1f} % |')
open(sys.argv[1],'w').write('\n'.join(out)+'\n')
