# usage: cells.py ; one line a cell in cells.txt: NOPM and each transaction type's p50/p99/p99.9/max
import json,glob
for l in open('cells.txt'):
    lab,case,binr,d=l.split()
    for f in glob.glob(d+'/*/rep1/driver.json'):
        j=json.load(open(f)); t=j['tx']
        print(f"{lab:22s} {binr[-1]} nopm {j['throughput']['nopm']:8.0f} | "+" | ".join(f"{k[:5]} {t[k]['p50_ms']:.1f}/{t[k]['p99_ms']:.0f}/{t[k]['p999_ms']:.0f}/{t[k]['max_ms']:.0f}" for k in ('new_order','payment','delivery','order_status','stock_level')))
