import json,sys
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
c=json.load(open(R+rep+'/collect.json'))
s=c['engine_start']; e=c['engine_end']
print(s['wait_stats'][0], s['commit_wait_spans'][0], s['lock_waits'][0], s['access_stats'][0])
ws={(r[0],r[1]):r for r in s['wait_stats']}
print('wait_stats rollup delta: event class count time_s mean_us')
for r in e['wait_stats']:
    if r[0] is None:
        b=ws.get((r[0],r[1]),[0,0,0,0,0,0])
        n=r[3]-b[3]; t=r[4]-b[4]
        if n: print('  %-28s %-10s %10d %9.1f %9.1f'%(r[1],r[2],n,t/1e6,t/n))
cs={(r[0],r[1]):r for r in s['commit_wait_spans']}
agg={}
for r in e['commit_wait_spans']:
    b=cs.get((r[0],r[1]),[0,0,0,0,0])
    a=agg.setdefault(r[1],[0,0]); a[0]+=r[2]-b[2]; a[1]+=r[3]-b[3]
print('commit spans (sum over cores incl. maybe rollup):')
cores=set(r[0] for r in e['commit_wait_spans']); print(' cores',cores)
for k,(n,t) in agg.items(): print('  %-22s %10d %9.1f s %8.1f us'%(k,n,t/1e6,t/n if n else 0))
# lock waits ring by rel
import collections
lw=e['lock_waits']
by=collections.defaultdict(lambda:[0,0,collections.Counter()])
for r in lw:
    a=by[(r[6],r[3],r[4])]; a[0]+=1; a[1]+=r[2]; a[2][r[5]]+=1
for k,(n,t,o) in sorted(by.items(), key=lambda x:-x[1][1]): print('  rel/unit/mode',k,n,'mean_us %.0f'%(t/n),dict(o))
ms={(r[0],r[1]):r[2] for r in s['meta']}; me={(r[0],r[1]):r[2] for r in e['meta']}
for k,v in me.items():
    if k[0] in ('txn','commit_wait','wal') :
        try: print(k, float(v)-float(ms.get(k,0)))
        except: pass
