import json,sys,re
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
c=json.load(open(B+rep+'/collect.json'))
ee=c['engine_end']; es=c['engine_start']
ms={(r[0],r[1]):r[2] for r in es['meta']}
per={}
names=set()
for r in ee['meta']:
    if r[0]=='load':
        m=re.match(r'load_c(\d+)_(.*)',r[1])
        if m:
            try: v=int(r[2])-int(ms.get((r[0],r[1]),0))
            except: continue
            per.setdefault(m.group(2),{})[int(m.group(1))]=v
for k,v in per.items():
    print(k,[v.get(i) for i in range(8)],'sum',sum(v.values()))
# lock waits by core for oc_new_order in ring -> which cores host delivery workers
from collections import Counter
lw=ee['lock_waits']
print('ring new_order waits by core',sorted(Counter(r[1] for r in lw if r[6]==4052).items()))
# wait_stats rollup
ws={(r[0],r[1]):r for r in es['wait_stats']}
print('wait_stats rollup:')
for r in ee['wait_stats']:
    if r[0] is None:
        s=ws.get((r[0],r[1]),[0]*6)
        print('  ',r[1],r[2],'count',r[3]-s[3],'s',round((r[4]-s[4])/1e6,1))
