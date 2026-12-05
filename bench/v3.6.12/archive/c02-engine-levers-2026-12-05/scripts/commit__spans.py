import json,sys
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
reps=['rep1','rep2','rep3','rep3.set-aside-oracle-io']
out={}
for rep in reps:
    d=json.load(open(B+rep+'/collect.json'))
    e=d['engine_end']; s=d['engine_start']
    def tab(x):
        return {(r[0],r[1]):(r[2],r[3],r[4]) for r in x['commit_wait_spans']}
    te,ts=tab(e),tab(s)
    res={}
    for (c,n),v in te.items():
        if c is None:
            v0=ts.get((c,n),(0,0,0))
            res[n]=(v[0]-v0[0], v[1]-v0[1], v[2])
    out[rep]=res
    print('==',rep, 'window_ns',d['window_ns'])
    for n in sorted(res):
        c,t,m=res[n]
        print(f'  {n:28s} count={c:10d} total_us={t:14d} mean_us={(t/c if c else 0):9.1f} max_us={m}')
    # per-core sum check
    sc=sum(te[(c,'commits')][0]-ts.get((c,'commits'),(0,0,0))[0] for c in range(8))
    print('  per-core commits sum',sc)
