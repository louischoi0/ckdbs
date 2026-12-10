#!/usr/bin/env python3
"""Markdown tables of every cell of this run, in the order they ran. usage: mktable.py"""
import json, glob, os, re, subprocess, sys
R = os.path.expanduser('~/bench-runs/g1796863950772')
sys.path.insert(0, R)
import cells
rows = []
for rd in sorted(glob.glob(R + '/dpa-runs/*')):
    for p in sorted(glob.glob(rd + '/DBC*/rep*')):
        if 'discard' in p or not os.path.exists(p + '/driver.json'): continue
        c = cells.cell(p)
        try:
            hl = json.load(open(p + '/host_load.json')); pr = hl.get('device_probe') or {}
            c['probe'] = pr.get('syncs'); c['guard'] = hl.get('guard', {}).get('clean')
        except Exception: c['probe'] = None; c['guard'] = None
        c['run'] = os.path.basename(rd); c['case'] = p.split('/')[-2]
        rows.append(c)
def f(x, n=0): return '-' if x is None else (f'{x:,.{n}f}')
print('| run (start, local) | case | pre-cell probe (syncs / 2 s) | TPS | NOPM | device KB/commit | device write MiB/s | log KB/commit | w3 + w4 (us/commit) | of it beside data | checks | failed | deadlock / serialization | guard |')
print('|---|---|---|---|---|---|---|---|---|---|---|---|---|---|')
for c in rows:
    sp = c.get('spans') or {}
    w = (sp.get('w3_sync_wait', {}).get('us_per_commit', 0) + sp.get('w4_sync', {}).get('us_per_commit', 0)) if sp else None
    b = (sp.get('w3_beside_data', {}).get('us_per_commit', 0) + sp.get('w4_beside_data', {}).get('us_per_commit', 0)) if sp else None
    ok = all(x['ok'] for x in c.get('checks', [])) if c.get('checks') else None
    print(f"| `{c['run'].replace('-smoke','')}` | `{c['case']}` | {f(c['probe'])} | {f(c['tps'])} | {f(c['nopm'])} | {c['kb_commit']} | {c['write_mib_s']} | {c.get('log_kb_commit','-')} | {f(w)} | {f(b)} | {str(ok).lower()} | {c['failed']} | {c['aborts']['deadlock']} / {c['aborts']['serialization']} | {str(c['guard']).lower()} |")
print()
print('| case (run) | transaction | p50 | p90 | p99 | p99.9 |')
print('|---|---|---|---|---|---|')
for c in rows:
    for k, v in c['tx'].items():
        print(f"| `{c['case']}` (`{c['run'].replace('-smoke','')[9:]}`) | {k} | {v[0]} | {v[1]} | {v[2]} | {v[3]} |")
print()
print('| case (run) | ' + ' | '.join(['cpu.on_cpu', 'commit.wal_flush', 'sched.run_queue', 'sysio.wal_write', 'io.page_read', 'sysio.checkpoint', 'app.lock_wait']) + ' |')
print('|---|---|---|---|---|---|---|---|')
for c in rows:
    w = c.get('waits_us_per_tx') or {}
    print(f"| `{c['case']}` (`{c['run'].replace('-smoke','')[9:]}`) | " + ' | '.join(str(w.get(k, '<5')) for k in ['cpu.on_cpu', 'commit.wal_flush', 'sched.run_queue', 'sysio.wal_write', 'io.page_read', 'sysio.checkpoint', 'app.lock_wait']) + ' |')
