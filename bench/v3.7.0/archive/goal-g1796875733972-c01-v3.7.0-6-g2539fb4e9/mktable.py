import sys,json,glob,subprocess,os,re
from collections import defaultdict
R=os.path.expanduser('~/bench-runs/g1796875733972')
logs=''.join(open(f'{R}/{f}').read() for f in ('stage1.log','stage2.log','stage3.log') if os.path.exists(f'{R}/{f}'))
probe={}
for m in re.finditer(r'\[(\d\d:\d\d:\d\d)\] (DBC0\d-KDS-v3.7.0-\w\w) rep 1: device probe ([\d,]+) syncs in 2 s, (\d+) us a write',logs):
    probe.setdefault(m.group(2),[]).append((m.group(3),m.group(4)))
out=subprocess.run(['python3',R+'/cells.py']+sorted(glob.glob(R+'/dpa-runs/*')),capture_output=True,text=True).stdout
rows=[json.loads(l) for l in out.splitlines() if l.startswith('{')]
seen=defaultdict(int)
print('| run (start, UTC-5) | case | pre-cell probe (syncs / 2 s, us a write) | TPS | NOPM | device KB/commit | device write MiB/s | log KB/commit | w3 + w4 (us/commit) | server CPU (s) | checks | failed | aborts |')
print('|---|---|---|---|---|---|---|---|---|---|---|---|---|')
for r in rows:
    run,case,_=r['cell'].split('/'); sp={k:v['us_per_commit'] for k,v in r.get('spans',{}).items()}
    pr=probe.get(case,[('?','?')]); p=pr[min(seen[case],len(pr)-1)]; seen[case]+=1
    print(f"| `{run.replace('-smoke','')}` | `{case}` | {p[0]}, {p[1]} | {r['tps']:,.0f} | {r['nopm']:,.0f} | {r['kb_commit']} | {r['write_mib_s']} | {r.get('log_kb_commit')} | {sp.get('w3_sync_wait',0)+sp.get('w4_sync',0):,.0f} | {r['cpu_s']} | {all(c['ok'] for c in r.get('checks',[]))} | {r['failed']} | {sum(r['aborts'].values())} |")
print()
print('| case (run) | NewOrder p50 / p90 / p99 / p99.9 (ms) | Payment | OrderStatus | Delivery | StockLevel |')
print('|---|---|---|---|---|---|')
for r in rows:
    run,case,_=r['cell'].split('/'); f=lambda k:' / '.join(f'{x:.2f}' if x<10 else f'{x:.1f}' for x in r['tx'][k])
    print(f"| `{case}` (`{run[9:15]}`) | {f('new_order')} | {f('payment')} | {f('order_status')} | {f('delivery')} | {f('stock_level')} |")
print()
print('| case (run) | cpu.on_cpu | commit.wal_flush | sched.run_queue | sysio.wal_write | sysio.checkpoint | io.page_read | app.lock_wait |')
print('|---|---|---|---|---|---|---|---|')
for r in rows:
    run,case,_=r['cell'].split('/'); w=r.get('waits_us_per_tx',{})
    print(f"| `{case}` (`{run[9:15]}`) | "+' | '.join(str(round(w.get(k,0))) for k in ('cpu.on_cpu','commit.wal_flush','sched.run_queue','sysio.wal_write','sysio.checkpoint','io.page_read','app.lock_wait'))+' |')
