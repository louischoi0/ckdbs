import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
pat=sys.argv[2:] 
d=json.load(open(base+rep+'/collect.json'))
s={(r[0],r[1]):r[2] for r in d['engine_start']['meta']}
e={(r[0],r[1]):r[2] for r in d['engine_end']['meta']}
for k in e:
    if pat and not any(p in k[0] or p in k[1] for p in pat): continue
    a=s.get(k); b=e[k]
    try:
        dl=float(b)-float(a)
        print(f"{k[0]:18s} {k[1]:48s} start={a} end={b} delta={dl:,.0f}")
    except Exception as ex:
        print(k, a, b)
