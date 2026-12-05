import json
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
reps=['rep1','rep2','rep3','rep3.set-aside-oracle-io']
D={}
for rep in reps:
    d=json.load(open(B+rep+'/collect.json'))
    e={(r[0],r[1]):r[2] for r in d['engine_end']['meta']}
    s={(r[0],r[1]):r[2] for r in d['engine_start']['meta']}
    D[rep]=(s,e,d)
def num(x):
    try: return float(x)
    except: return None
keys=[k for k in D['rep1'][1] if k[0] in ('wal','commit_wait','contention','pool','disk_queue','checkpoint') ]
print('%-46s'%'field',*['%16s'%r[:16] for r in reps])
for k in keys:
    row=[]
    for rep in reps:
        s,e,_=D[rep]
        a,b=num(s.get(k)),num(e.get(k))
        row.append('%16.0f'%(b-a) if a is not None and b is not None else '%16s'%str(e.get(k))[:16])
    print('%-46s'%(k[0]+'.'+k[1]),*row)
print()
for rep in reps:
    s,e,d=D[rep]
    o0,o1=d['os_start']['disk'],d['os_end']['disk']
    dd={k:o1[k]-o0[k] for k in o1}
    print(rep,'disk',dd,'ms/write %.2f'%(dd['write_ms']/dd['writes']),'GB %.1f'%(dd['write_sectors']*512/1e9),'util %.3f'%(dd['io_ms']/600000),'avgq %.1f'%(dd['weighted_ms']/600000), 'KB/write %.1f'%(dd['write_sectors']*512/dd['writes']/1e3))
    c0,c1=d['os_start']['cpu'],d['os_end']['cpu']
    print('   cpu', {k:(c1[k]-c0[k] if isinstance(c1[k],(int,float)) else None) for k in c1} if isinstance(c1,dict) else c1)
    print('   procs',str(d['os_end']['procs'])[:600])
