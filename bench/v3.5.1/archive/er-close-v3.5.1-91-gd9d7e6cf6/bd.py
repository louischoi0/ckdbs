import json,statistics as S
R='/home/ukjin/er-close-run/json/'
for cell in ('s2m-one-booker','s2-one-booker'):
  for ph in ('booking','customer-statement','manifest-scan'):
    for e in ('old','new','pg'):
        v={}
        for r in range(1,6):
            d=json.load(open(f'{R}r{r}-{cell}-{e}.json'))
            p={x['name']:x for x in d['phases']}[ph]
            for k,x in p['breakdown'].items():
                if x is not None: v.setdefault(k,[]).append(x)
            for k in ('client_cpu_us_per_op','client_decode_us_per_op','server_cpu_us_per_op'):
                if p.get(k) is not None: v.setdefault(k,[]).append(p[k])
            v.setdefault('compile_us',[]).append(p['raw'].get('compile_us',0))
            v.setdefault('wall_s',[]).append(p['wall_s'])
        print(cell,ph,e,{k:round(S.median(x),1) for k,x in v.items()})
