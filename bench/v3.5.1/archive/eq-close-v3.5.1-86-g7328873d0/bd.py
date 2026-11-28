import json,statistics as S
R='/home/ukjin/eq-close-run/json'
for c in ['kds-old-strict','kds-new-strict','kds-old-group','kds-new-group','pg']:
    for k in ['order-status','stock-level','payment','new-order']:
        bs=[]
        for r in (1,2,3):
            d=json.load(open(f'{R}/r{r}-{c}.json')); p={x['name']:x for x in d['phases']}[k]
            b=p['breakdown']; bs.append((b.get('parse_optimise'),b.get('execution'),b.get('commit'),b.get('formatting_client'),p['client_cpu_us_per_op'],p['server_cpu_us_per_op'],p['latency']['mean_us']))
        m=lambda i: S.median([x[i] or 0 for x in bs])
        print(c,k,'pq %.1f exec %.1f commit %.1f fmt %.1f | clientcpu %.1f servercpu %.1f | mean %.1f'%tuple(m(i) for i in range(7)))
