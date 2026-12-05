import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in sys.argv[1:]:
    c=json.load(open(base+rep+'/collect.json'))
    def m(e): return {(r[0],r[1]):r for r in e['wait_stats']}
    a,b=m(c['engine_start']),m(c['engine_end'])
    print(rep)
    rows=[]
    for k,r in b.items():
        if k[0] is not None: continue
        p=a.get(k)
        cnt=r[3]-(p[3] if p else 0); t=r[4]-(p[4] if p else 0)
        rows.append((t,k[1],r[2],cnt))
    rows.sort(reverse=True)
    for t,ev,cl,cnt in rows:
        if cnt: print(f"{ev:36s} {cl:12s} count={cnt:12,d} time_s={t/1e6:10.1f} per_us={t/cnt:9.1f}")
