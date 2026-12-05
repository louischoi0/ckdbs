import json,sys
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
for rep in ['rep1','rep2','rep3','rep3.set-aside-oracle-io']:
    d=json.load(open(B+rep+'/driver.json'))
    c=json.load(open(B+rep+'/collect.json'))
    print('=====',rep)
    i=d['inputs']; t=d['tx']
    print('nopm',d['throughput']['nopm'],'deliv commits',t['delivery']['commits'],'queued',i['deliveries_queued'],'ratio',t['delivery']['commits']/i['deliveries_queued'],'p50',t['delivery']['p50_ms'],'p90',t['delivery']['p90_ms'])
    print('districts_skipped',i['districts_skipped'],'lost_race',i['delivery_lost_race'],'race_exhausted',i['delivery_race_exhausted'])
    s=d['series']
    for k,v in s.items():
        print(k,len(v),type(v[0]), v[:3])
    def mins(a): return [round(sum(a[j*60:(j+1)*60]),1) for j in range(10)]
    print('delivery per min',mins(s['delivery_1s']))
    q=s['delivery_queue_1s']; print('queue at 60s marks',[q[j*60+59] for j in range(10)])
    oc=mins(s['oldest_calls_1s']); ou=mins(s['oldest_us_1s'])
    print('oldest calls/min',oc)
    print('oldest us/call per min',[round(u/c_,1) if c_ else None for u,c_ in zip(ou,oc)])
    print('tps per min',[round(x/60) for x in mins(s['tps_1s'])])
    print(list(c.keys()))
    es,ee=c['engine_start'],c['engine_end']
    print(list(es.keys()))
