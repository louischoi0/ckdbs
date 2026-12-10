#!/usr/bin/env python3
"""usage: brief.py [cells.txt] - one short line a cell listed in cells.txt."""
import json, subprocess, sys, glob
R = '/home/ukjin/bench-runs/g1796882317000'
for line in open(sys.argv[1] if len(sys.argv) > 1 else R + '/cells.txt'):
    case, b, d = line.split()
    reps = sorted(glob.glob(d + '/' + case + '/rep*'))
    if not reps: print(case, b, 'no rep'); continue
    out = subprocess.run(['python3', R + '/show.py', reps[-1]], capture_output=True, text=True).stdout.strip()
    try: o = json.loads(out)
    except Exception: print(case, b, out[:200]); continue
    tx = o['tx']
    print(f"{case[:5]} {b} {d[-21:-6]} tps={o['tps']:.0f} nopm={o['nopm']:.0f} cpu_us_tx={o['cpu_us_tx']} ft_wait_s={o['ft_wait_s']} ft_waits_M={o['ft_waits_M']} parks={o['ft_parks']} "
          f"sync_us={o['sync_wait_us_commit']} devw_ms={o['dev_write_ms']} aborts={sum(o['aborts'].values())} failed={o['failed']} checks={all(c['ok'] for c in o['checks']) if o['checks'] else None} "
          f"NO p50/p99/p999={tx['new_order'][0]}/{tx['new_order'][2]}/{tx['new_order'][3]} PAY={tx['payment'][0]}/{tx['payment'][2]}/{tx['payment'][3]} DEL={tx['delivery'][0]}/{tx['delivery'][2]}/{tx['delivery'][3]} "
          f"OS={tx['order_status'][0]}/{tx['order_status'][2]}/{tx['order_status'][3]} SL={tx['stock_level'][0]}/{tx['stock_level'][2]}/{tx['stock_level'][3]} lockwait_us_tx={o['waits_us_per_tx'].get('app.lock_wait')} other={o['other_latch_wait_s']}")
