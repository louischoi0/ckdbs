import json
R='/home/ukjin/er-close-run/json/'
for k in ('new-order','payment','delivery'):
  for e in ('old','new'):
    out=[]
    for r in range(1,7):
        d=json.load(open(f'{R}r{r}-s5-one-terminal-{e}.json'))
        ph={p['name']:p for p in d['phases']}[k]['latency']
        out.append((round(ph['p95_us']),round(ph['p99_us']),round(ph['max_us'])))
    print(k,e,out)
