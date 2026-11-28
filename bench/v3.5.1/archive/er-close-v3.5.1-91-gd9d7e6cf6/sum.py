import sys,statistics as S
sys.path.insert(0,'/home/ukjin/er-close-run')
from an import load,row,phases,verdict
cells=sys.argv[1:]
print('cell | rounds | phases (ops>=50) | median p50 ratio NEW/OLD | min..max p50 ratio | median srv-CPU ratio | min..max CPU ratio | mean-resolvable (faster/slower) | p50-resolvable (faster/slower)')
for c in cells:
    O=load(c,'old'); N=load(c,'new')
    pr=[];cr=[];rs=[0,0];ps=[0,0];nph=0
    for ph in phases(c):
        o,n=row(O,ph),row(N,ph)
        if not o or not n or o['ops']<50: continue
        nph+=1
        if o['p50']: pr.append(n['p50']/o['p50'])
        if o['cpu'] and n['cpu']: cr.append(n['cpu']/o['cpu'])
        d,fl,v=verdict(o,n)
        if v.startswith('RESOLVABLE'): rs[0 if 'faster' in v else 1]+=1
        # p50 spread: per-round p50
        def p50s(D):
            return [D[r][ph]['latency']['p50_us'] for r in D if D[r] and ph in D[r]]
        po,pn=p50s(O),p50s(N)
        so=(max(po)-min(po))/S.median(po); sn=(max(pn)-min(pn))/S.median(pn)
        dd=(S.median(pn)-S.median(po))/S.median(po)
        if abs(dd)>max(so,sn): ps[0 if dd<0 else 1]+=1
    f=lambda x:f'{S.median(x):.3f}' if x else '-'
    g=lambda x:f'{min(x):.2f}..{max(x):.2f}' if x else '-'
    print(f'{c} | {len(O)} | {nph} | {f(pr)} | {g(pr)} | {f(cr)} | {g(cr)} | {rs[0]}/{rs[1]} | {ps[0]}/{ps[1]}')
