import json,sys,statistics as st
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
c=json.load(open(B+rep+'/collect.json'))
ee=c['engine_end']; es=c['engine_start']
oid={r[1]:r[0] for r in ee['relation_stats']}
print({k:v for k,v in oid.items() if k.startswith('oc_')})
lw=ee['lock_waits']
print('ring',len(lw),'seq',lw[0][0],lw[-1][0])
from collections import Counter,defaultdict
g=defaultdict(list)
for r in lw:
    g[(r[6],r[3],r[4],r[5])].append(r[2])
inv={v:k for k,v in oid.items()}
for k,v in sorted(g.items(),key=lambda x:-sum(x[1])):
    v.sort()
    n=len(v)
    print(inv.get(k[0],k[0]),k[1:],'n',n,'sum_ms',round(sum(v)/1e3,1),'mean',round(sum(v)/n),'p10',v[n//10],'p50',v[n//2],'p90',v[min(n-1,n*9//10)],'max',v[-1])
# histogram of oc_new_order waits
no=[r[2] for r in lw if r[6]==oid['oc_new_order']]
no.sort()
bins=[0,500,1000,2000,3000,4000,6000,8000,10000,12000,15000,20000,30000,50000,10**9]
h=Counter()
for x in no:
    for i in range(len(bins)-1):
        if bins[i]<=x<bins[i+1]: h[bins[i]]+=1;break
print('oc_new_order hist',sorted(h.items()))
# per core
pc=Counter(r[1] for r in lw if r[6]==oid['oc_new_order'])
print('by core',sorted(pc.items()))
# meta fields mentioning retire / lock
ms={(r[0],r[1]):r[2] for r in es['meta']}
for r in ee['meta']:
    k=(r[0],r[1])
    if any(s in (r[0]+r[1]) for s in ['retire','lock','tomb','purge','wake','deadlock','rerun','conflict']):
        print(k,ms.get(k),r[2])
