import json,sys
R='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
c=json.load(open(R+rep+'/collect.json'))
d=json.load(open(R+rep+'/driver.json'))
s=c['engine_start']; e=c['engine_end']
def idx(rows,k=1): 
    return {tuple(r[:k]) if k>1 else r[0]: r for r in rows}
ss=idx(s['statement_stats']); es=idx(e['statement_stats'])
print('statement: calls refused mean_us max_us rows/call pages/call reads cpu_us/call')
tot_pages=0
for k,r in es.items():
    b=ss.get(k,[k,0,0,0,0,0,0,0,0])
    calls=r[1]-b[1]
    if calls<=0: continue
    z=lambda x:x or 0; tu=z(r[3])-z(b[3]); rows=z(r[5])-z(b[5]); pg=z(r[6])-z(b[6]); cpu=z(r[8])-z(b[8])
    tot_pages+=pg
    print('%-95s %8d %5d %8.1f %8d %7.2f %7.2f %6d %7.1f tot_s %.1f cpu_s %.1f'%(k[:95],calls,z(r[2])-z(b[2]),tu/calls,z(r[4]),rows/calls,pg/calls,z(r[7])-z(b[7]),cpu/calls,tu/1e6,cpu/1e6))
print('total pages by statements',tot_pages)
print('relation_stats')
sr=idx(s['relation_stats'],2); er=idx(e['relation_stats'],2)
for k,r in er.items():
    b=sr.get(k)
    print(k, 'start',b[2:], 'end', r[2:])
ms={(r[0],r[1]):r[2] for r in s['meta']}; me={(r[0],r[1]):r[2] for r in e['meta']}
def num(x):
    try: return float(x)
    except: return None
for k,v in me.items():
    if any(t in k[0] or t in k[1] for t in ['pool','contention','retire','tombstone','sched','purge']):
        a=num(ms.get(k)); b=num(v)
        if a is not None and b is not None: print(k, a, b, 'delta', b-a)
        else: print(k, ms.get(k), v)
