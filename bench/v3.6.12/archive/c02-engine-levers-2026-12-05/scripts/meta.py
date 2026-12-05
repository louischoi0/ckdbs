import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
pat=sys.argv[2:] 
c=json.load(open(base+rep+'/collect.json'))
s={ (r[0],r[1]):r[2] for r in c['engine_start']['meta']}
e={ (r[0],r[1]):r[2] for r in c['engine_end']['meta']}
for k in e:
    if pat and not any(p in k[0] or p in k[1] for p in pat): continue
    a=s.get(k); b=e[k]
    try:
        d=float(b)-float(a) if a is not None else None
        print(f"{k[0]}.{k[1]}: start={a} end={b} delta={d:,.0f}" if d is not None else f"{k[0]}.{k[1]}: end={b}")
    except Exception:
        print(f"{k[0]}.{k[1]}: start={a} end={b}")
