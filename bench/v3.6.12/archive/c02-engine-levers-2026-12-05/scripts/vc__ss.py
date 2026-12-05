import json
B='/home/ukjin/bench-runs/dpa/runs/20261204-215506/DBC-C02-ICR-KDS-0015/'
d=json.load(open(B+'rep1/collect.json'))
e=d['engine_end']; s=d['engine_start']
S={r[0]:r for r in s['statement_stats']}
for r in e['statement_stats']:
    s0=S.get(r[0],[0]*9)
    dc=r[1]-s0[1]; dr=r[2]-s0[2]
    if dc>50000 or dr>1000:
        print('%-70s calls=%9d refused=%9d total_ms/call=%.2f cpu_us/call=%.0f'%(r[0][:70],dc,dr,(r[3]-s0[3])/1e3/max(dc,1),(r[8]-s0[8])/max(dc,1)))
# wait stats rollup top
W={(r[0],r[1]):r for r in s['wait_stats']}
rows=[]
for r in e['wait_stats']:
    if r[0] is None:
        s0=W.get((r[0],r[1]),r)
        rows.append((r[4]-s0[4],r[3]-s0[3],r[1]))
for t,n,ev in sorted(rows,reverse=True)[:22]:
    print('  %-34s n=%11d s=%9.1f us/wait=%8.1f'%(ev,n,t/1e6,t/max(n,1)))
