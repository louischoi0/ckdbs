import json
R='/home/ukjin/er-close-run/json/'
for e in ('old','new'):
    print(e,'payment cpu',[round({p['name']:p for p in json.load(open(f'{R}r{r}-s5-one-terminal-{e}.json'))['phases']}['payment']['server_cpu_us_per_op'],1) for r in range(1,7)])
    print(e,'4bk stmt p50',[round({p['name']:p for p in json.load(open(f'{R}r{r}-s2-four-bookers-{e}.json'))['phases']}['customer-statement']['latency']['p50_us'],1) for r in range(1,6)])
