import json,sys
base='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
rep=sys.argv[1]
d=json.load(open(base+rep+'/collect.json'))
s={r[0]:r for r in d['engine_start']['statement_stats']}
e={r[0]:r for r in d['engine_end']['statement_stats']}
rows=[]
for k,r in e.items():
    a=s.get(k,[k]+[0]*8)
    dl=[ ((r[i] or 0)-(a[i] or 0)) if i!=4 else (r[i] or 0) for i in range(1,9)]
    rows.append((k,dl))
rows.sort(key=lambda x:-x[1][5])
tp=sum(x[1][5] for x in rows); tc=sum(x[1][7] for x in rows); tu=sum(x[1][2] for x in rows)
print('total pages',tp,'cpu_us',tc,'total_us',tu)
print('calls refused total_us max_us rows_ex pages page_reads cpu_us')
for k,dl in rows:
    c=dl[0] or 1
    print(f"{k[:90]:90s} calls={dl[0]:>9} ref={dl[1]:>7} tot/call={dl[2]/c:8.1f}us rows/call={dl[4]/c:7.1f} pages/call={dl[5]/c:7.1f} pages={dl[5]:>11} cpu/call={dl[7]/c:7.1f} cpu={dl[7]/1e6:7.1f}s")
