import json,os,statistics as S
R=os.environ['HOME']+'/eq-close-run/json4'
cells=['kds-old-group','kds-new-group','kds-old-strict','kds-new-strict','pg']
KINDS=['order-status','stock-level','payment','new-order','delivery']
med=S.median
D={}
for c in cells:
    D[c]={}
    for r in (1,2):
        d=json.load(open(f'{R}/r{r}-{c}.json'))
        assert not d.get('failed'),(c,r)
        D[c][r]=(d,{p['name']:p for p in d['phases']})
print('checks',{c:[(all(x['ok'] for x in D[c][r][0]['checks']),D[c][r][0]['meta']['mix']['transactions_failed']) for r in D[c]] for c in cells})
print('mix: ops/round, nopm, mean, p0 p25 p50 p95 p99 (median), spread of means')
for c in cells:
    P=[D[c][r][1]['mix']['latency'] for r in D[c]]
    means=[p['mean_us'] for p in P]
    print(c,[p['ops'] for p in P],[round(D[c][r][0]['meta']['mix']['new_orders_per_minute']) for r in D[c]],round(med(means),1),*[round(med([p[x] for p in P]),1) for x in('p0_us','p25_us','p50_us','p95_us','p99_us')],'spread %d%%'%((max(means)-min(means))/med(means)*100),'thr',[round(D[c][r][1]['mix']['throughput_ops']) for r in D[c]])
print('mix per kind')
for c in cells:
    for k in KINDS:
        P=[D[c][r][1]['mix']['kinds'][k] for r in D[c] if k in D[c][r][1]['mix'].get('kinds',{})]
        if P: print(c,k,round(med([p['ops'] for p in P])),*[round(med([p[x] for p in P]),1) for x in('p0_us','p25_us','p50_us','p95_us','p99_us','mean_us')])
print('breakdown mix commit/exec per op, flush n/op')
for c in cells:
    P=[D[c][r][1]['mix'] for r in D[c]]
    ev=[next(((e['count'],e['total_us']) for e in p['events'] if e['name']=='commit.wal_flush'),(0,0)) for p in P]
    ops=[p['latency']['ops'] for p in P]
    print(c,'commit',round(med([(p['breakdown'] or {}).get('commit') or 0 for p in P]),1),'exec',round(med([(p['breakdown'] or {}).get('execution') or 0 for p in P]),1),'flush n/op',round(med([a/o for (a,b),o in zip(ev,ops)]),3),'flush us/op',round(med([b/o for (a,b),o in zip(ev,ops)]),1),'servercpu',round(med([p['server_cpu_us_per_op'] for p in P]),1))
