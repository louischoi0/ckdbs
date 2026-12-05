import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
d=json.load(open(base+rep+'/collect.json'))
print(d.keys())
for k in ('engine_start','engine_end','os_start','os_end'):
    v=d[k]
    print(k,type(v), list(v.keys()) if isinstance(v,dict) else len(v))
e=d['engine_end']
for k,v in e.items():
    if isinstance(v,list):
        print(k,len(v), v[0] if v else None)
    elif isinstance(v,dict):
        print(k,'dict',list(v.keys())[:20])
    else:
        print(k,v)
