import json,glob,sys
o=[l.split() for l in open('/home/ukjin/bench-runs/g1798104032323/cells.txt')]
print("| cell | type | commits | mean | p50 | p90 | p95 | p99 | p99.9 | max |\n|---|---|---|---|---|---|---|---|---|---|")
for c,case,b,d in o:
    t=json.load(open(glob.glob(d+'/*/rep1/driver.json')[0]))['tx']
    for n in ('new_order','payment','delivery','order_status','stock_level'):
        q=t[n]; print(f"| `{c}` | {n} | {q['commits']:,} | {q['mean_ms']:.2f} | {q['p50_ms']:.2f} | {q['p90_ms']:.2f} | {q['p95_ms']:.2f} | {q['p99_ms']:.2f} | {q['p999_ms']:.2f} | {q['max_ms']:,.0f} |")
