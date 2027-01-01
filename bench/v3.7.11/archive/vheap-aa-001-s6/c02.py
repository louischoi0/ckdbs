import json
for f in ('oltpc-1','diag1','oltpc-2'):
    rows=[r for r in json.load(open(f+'.json')) if r['part']=='oltpc' and r['config']=='C02']
    for arm in ('A','A2','B'):
        m=sorted((r for r in rows if r['arm']==arm),key=lambda r:r['round'])
        for t in ('order_status','stock_level','payment'):
            print(f,arm,t,'p50',[round(r['lat'][t]['p50']) for r in m],'n',m[0]['lat'][t]['n'])
        print('   cpu',[round(r['cpu_us_op'],1) for r in m],'tps',[round(r['tps']) for r in m], 'filled',[r['meta'].get('varheap_slots_filled') for r in m])
