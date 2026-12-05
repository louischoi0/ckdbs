import json
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ['rep1','rep3.set-aside-oracle-io']:
    d=json.load(open(B+rep+'/driver.json'))
    print('==',rep,'series keys',list(d['series'].keys()))
    for k,v in d['tx'].items():
        print('  ',k,{kk:(round(vv,2) if isinstance(vv,float) else vv) for kk,vv in v.items() if not isinstance(vv,(list,dict))})
        for kk,vv in v.items():
            if isinstance(vv,(list,dict)): print('      ',kk,str(vv)[:700])
