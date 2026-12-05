import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
out={}
for rep in sys.argv[1:]:
    d=json.load(open(base+rep+'/collect.json'))
    s=d['engine_start'];e=d['engine_end']
    a={(r[0],r[1]):r[2:] for r in s['commit_wait_spans']}
    b={(r[0],r[1]):r[2:] for r in e['commit_wait_spans']}
    cores=sorted(set(str(k[0]) for k in b))
    names=[]
    for r in e['commit_wait_spans']:
        if r[1] not in names: names.append(r[1])
    res={}
    for n in names:
        rows=[k for k in b if k[1]==n]
        # prefer per-core rows
        pc=[k for k in rows if k[0] is not None]
        use=pc if pc else rows
        cnt=sum(b[k][0]-a.get(k,[0,0,0])[0] for k in use)
        us=sum(b[k][1]-a.get(k,[0,0,0])[1] for k in use)
        res[n]=(cnt,us,[str(k[0]) for k in use][:3], len(use))
    out[rep]=res
    print('==',rep,'cores',cores)
    for n,(c,u,w,l) in res.items():
        print(f'{n:28s} cnt={c:10d} us={u:14d} mean_us={(u/c if c else 0):9.1f} rows={l} {w}')
