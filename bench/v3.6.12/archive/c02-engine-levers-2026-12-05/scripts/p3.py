import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
d=json.load(open(base+rep+'/collect.json'))
os0=d['os_start']; os1=d['os_end']
print(json.dumps(os0['procs'])[:1500])
print(json.dumps(os1['procs'])[:1500])
print(json.dumps(os0['cpu'])[:600])
print('window_ns',d['window_ns'])
dr=json.load(open(base+rep+'/driver.json'))
print(list(dr.keys()))
def show(o,dep=0,mx=2):
    if isinstance(o,dict):
        for k,v in o.items():
            if isinstance(v,(dict,list)) and dep<mx:
                print(' '*dep+k+':'); show(v,dep+1,mx)
            else:
                print(' '*dep+k, str(v)[:200])
    elif isinstance(o,list):
        for i,v in enumerate(o[:8]):
            show(v,dep+1,mx) if isinstance(v,(dict,list)) else print(' '*dep,str(v)[:200])
show(dr,0,2)
