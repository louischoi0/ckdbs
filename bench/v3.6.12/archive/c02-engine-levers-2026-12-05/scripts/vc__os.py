import json
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ['rep1','rep3.set-aside-oracle-io']:
    d=json.load(open(B+rep+'/collect.json'))
    a=d['os_start']; b=d['os_end']
    print('==',rep, list(b.keys()))
    for k,v in b.items():
        if isinstance(v,dict):
            for kk,vv in v.items():
                s=a.get(k,{}).get(kk)
                if isinstance(vv,(int,float)) and isinstance(s,(int,float)):
                    print('   %s.%s start=%s end=%s delta=%s'%(k,kk,s,vv,vv-s))
                else:
                    print('   %s.%s = %s'%(k,kk,str(vv)[:160]))
        else: print('  ',k,'=',str(v)[:200])
