import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
def n(x): return x or 0
for rep in sys.argv[1:]:
    c=json.load(open(base+rep+'/collect.json'))
    es,ee=c['engine_start'],c['engine_end']
    def ss(e):
        return {r[0]:r for r in e['statement_stats']}
    a,b=ss(es),ss(ee)
    rows=[]
    for k,r in b.items():
        p=a.get(k,[k,0,0,0,0,0,0,0,0])
        d=[n(r[i])-n(p[i]) for i in (1,2,3,5,6,7,8)]
        rows.append((d[0],k,d))
    rows.sort(reverse=True)
    tc=0;tu=0;tn=0
    print(rep)
    for calls,k,d in rows:
        if calls<=0: continue
        tc+=d[6]; tu+=d[2]; tn+=calls
        print(f"{calls:9d} ref={d[1]:5d} mean_us={d[2]/calls:9.1f} cpu_us={d[6]/calls:8.1f} rows={d[3]/calls:7.1f} pages={d[4]/calls:7.1f} pr={d[5]/calls:5.2f} cpuTot_s={d[6]/1e6:7.1f} | {k[:120]}")
    print('total cpu_s',tc/1e6,'total_s',tu/1e6,'calls',tn)
