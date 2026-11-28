import json,os,statistics as S
R=os.environ['HOME']+'/eq-close-run/json'
cells=['kds-old-group','kds-new-group','kds-old-strict','kds-new-strict','pg']
D={}
for c in cells:
    D[c]={}
    for r in (1,2,3):
        d=json.load(open(f'{R}/r{r}-{c}.json'))
        D[c][r]=(d,{p['name']:p for p in d['phases']})
med=S.median
def lat(ph,k):
    return ph['latency'] if k=='mix' else ph['kinds'][k]
KINDS=['order-status','stock-level','payment','new-order','delivery','mix']
print('## ratios (median of round means)')
for k in KINDS:
    md={};sp={}
    for c in cells:
        v=[lat(D[c][r][1]['mix' if k=='mix' else k],k)['mean_us'] for r in D[c]]
        md[c]=med(v); sp[c]=(max(v)-min(v))/med(v)*100
    print(k,'mean us',{c:round(v,1) for c,v in md.items()})
    print('   rate NEW/OLD group %.2fx strict %.2fx | PG/KDS-rate(KDS rate / PG rate): old-g %.2f new-g %.2f old-s %.2f new-s %.2f | spread%% %s'%(
      md['kds-old-group']/md['kds-new-group'],md['kds-old-strict']/md['kds-new-strict'],
      md['pg']/md['kds-old-group'],md['pg']/md['kds-new-group'],md['pg']/md['kds-old-strict'],md['pg']/md['kds-new-strict'],{c:round(v) for c,v in sp.items()}))
print('\n## mix per kind, median of rounds')
for c in cells:
    ks=set()
    for r in D[c]: ks|=set(D[c][r][1]['mix'].get('kinds',{}))
    for k in sorted(ks):
        P=[D[c][r][1]['mix']['kinds'][k] for r in D[c] if k in D[c][r][1]['mix']['kinds']]
        print(c,k,round(med([p['ops'] for p in P])),*[round(med([p[x] for p in P]),1) for x in('p0_us','p25_us','p50_us','p95_us','p99_us','mean_us')])
print('\n## mix ops and new orders/min per round')
for c in cells:
    print(c,[(D[c][r][1]['mix']['latency']['ops'],round(D[c][r][0]['meta']['mix']['new_orders_per_minute'])) for r in D[c]])
print('\n## checks, failed')
for c in cells:
    print(c,[(all(x['ok'] for x in D[c][r][0]['checks']),D[c][r][0]['meta']['mix']['transactions_failed']) for r in D[c]])
print('\n## breakdown commit us/op per kind (median) and execution')
for c in cells:
    for k in ['order-status','stock-level','payment','new-order','delivery','mix']:
        P=[D[c][r][1]['mix' if k=='mix' else k] for r in D[c]]
        print(c,k,'commit',round(med([(p['breakdown'] or {}).get('commit') or 0 for p in P]),1),'exec',round(med([(p['breakdown'] or {}).get('execution') or 0 for p in P]),1),'net',round(med([(p['breakdown'] or {}).get('network') or 0 for p in P]),1))
