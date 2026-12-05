import json,sys
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
d=json.load(open(R+'rep1/driver.json'))
def show(o,p='',depth=0):
    if isinstance(o,dict):
        for k,v in o.items():
            if isinstance(v,(dict,)):
                print(p+k+'/'); 
                if depth<3: show(v,p+'  ',depth+1)
            elif isinstance(v,list):
                print(p+k, 'list', len(v), str(v[:3])[:120])
            else: print(p+k, str(v)[:100])
show(d)
c=json.load(open(R+'rep1/collect.json'))
print(c.keys())
for k,v in c['engine_start'].items():
    print(k, type(v).__name__, len(v) if hasattr(v,'__len__') else v)
