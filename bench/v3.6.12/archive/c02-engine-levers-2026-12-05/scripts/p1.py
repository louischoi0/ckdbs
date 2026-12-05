import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
d=json.load(open(base+rep+'/collect.json'))
print(list(d.keys()))
s=d['engine_start']; e=d['engine_end']
for k in e:
    v=e[k]
    print(k, type(v).__name__, len(v) if hasattr(v,'__len__') else v)
print(type(d['os_start']), list(d['os_start'].keys()) if isinstance(d['os_start'],dict) else '')
