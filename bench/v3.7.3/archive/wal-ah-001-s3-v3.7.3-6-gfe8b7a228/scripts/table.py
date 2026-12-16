#!/usr/bin/env python3
"""usage: table.py <runs.jsonl> - markdown tables from runs.py's one JSON line a cell."""
import json, sys
rows = [json.loads(l) for l in open(sys.argv[1]) if l.startswith('{')]
def g(o, *ks, d='-'):
    for k in ks:
        if not isinstance(o, dict) or k not in o or o[k] is None: return d
        o = o[k]
    return o
print('| cell | arm | start (UTC-5) | probe syncs/2 s | TPS | NOPM | CPU us/tx | wal_flush us/tx | lock us/tx | dev write ms | aborts | failed | checks |')
print('|---|---|---|---|---|---|---|---|---|---|---|---|---|')
for o in rows:
    print(f"| {o['case']} | {o['arm']} | {o['stamp']} | {g(o,'device_probe','syncs')} | {o['tps']:.0f} | {o['nopm']} | {o['cpu_us_tx']} | "
          f"{g(o,'waits_us_per_tx','commit.wal_flush')} | {g(o,'waits_us_per_tx','app.lock_wait')} | {o['dev_write_ms']} | {o['aborts']} | {o['failed']} | {o['checks_ok']} |")
print()
print('| cell | arm | start | type | p50 ms | p90 ms | p99 ms | p99.9 ms |')
print('|---|---|---|---|---|---|---|---|')
for o in rows:
    for t in ('new_order', 'payment', 'order_status', 'delivery', 'stock_level'):
        v = o['tx'][t]
        print(f"| {o['case']} | {o['arm']} | {o['stamp'][-6:]} | {t} | {v[0]:.2f} | {v[1]:.2f} | {v[2]:.1f} | {v[3]:.0f} |")
print()
ks = [('in_window', 'runs in window'), ('started_in_window', 'runs started'), ('lost_ticks', 'lost ticks, runs started in window'), ('over_13500', 'runs over 13.5 s'), ('over_15000', 'runs over 15 s'),
      ('wall_ms_min_p50_p90_max', 'run wall ms min/p50/p90/max'), ('pages_p50', 'snapshot pages p50'), ('publish_pages_p50_max', 'publish_pages p50/max'),
      ('publish_left_p50', 'publish_left p50'), ('pace_share_p50', 'pace park % of run'), ('log_park_share_p50', 'log park % of run'),
      ('gate_parks_p50', 'gate parks p50'), ('log_park_ms_a_gate_park', 'ms a log park'), ('data_park_ms_p50_max', 'data park ms p50/max'),
      ('log_sync_beside_data_ms', 'log sync beside data ms'), ('log_syncs_beside_data_per_run', 'log syncs beside data a run'), ('commit_sync_ms_in_run', 'commit sync ms in run'),
      ('window_in_run_pct', 'window inside a run %'), ('commits_s_in_run', 'commits/s in run'), ('commits_s_outside', 'commits/s outside'), ('commits_s_window', 'commits/s window')]
print('| | ' + ' | '.join(f"{o['case']} {o['arm']} {o['stamp'][-6:]}" for o in rows) + ' |')
print('|---' * (len(rows) + 1) + '|')
for k, name in ks:
    print(f'| {name} | ' + ' | '.join(str(g(o, 'runs', k)).replace('[', '').replace(']', '').replace(', ', ' / ') for o in rows) + ' |')
print()
ko = [('n', 'runs overlapping the window'), ('completed', 'completed'), ('by_volume', 'asked for by volume'), ('wall_ms_max', 'run wall ms max'),
      ('over_13500', 'runs over 13.5 s'), ('over_15000', 'runs over 15 s'), ('lost_ticks', 'lost ticks (start gap over 22.5 s)'),
      ('start_gap_s_min_p50_max', 'start to start s min/p50/max'), ('end_to_start_s_min_p50_max', 'end to next start s min/p50/max'),
      ('log_since_newest_mib_p50_max', 'log since newest mark at entry, MiB p50/max'), ('log_since_oldest_mib_p50_max', 'log since oldest mark at entry, MiB p50/max'), ('cores', 'cores that ran')]
print('| every run overlapping the window | ' + ' | '.join(f"{o['case']} {o['arm']} {o['stamp'][-6:]}" for o in rows) + ' |')
print('|---' * (len(rows) + 1) + '|')
for k, name in ko:
    print(f'| {name} | ' + ' | '.join(str(g(o, 'runs_overlapping', k)).replace('[', '').replace(']', '').replace(', ', ' / ') for o in rows) + ' |')
print()
names = sorted({k for o in rows for k in (o.get('waits_us_per_tx') or {})})
print('| wait, us a transaction | ' + ' | '.join(f"{o['case']} {o['arm']} {o['stamp'][-6:]}" for o in rows) + ' |')
print('|---' * (len(rows) + 1) + '|')
for k in names:
    print(f'| {k} | ' + ' | '.join(str(g(o, 'waits_us_per_tx', k)) for o in rows) + ' |')
for k, name in (('sync_wait_us_commit', 'w3 sync wait, us a commit'), ('w4_sync_us_commit', 'w4 sync, us a commit'), ('log_kb_commit', 'log KB a commit'), ('log_mb', 'log MB'), ('image_mb', 'page image MB'), ('write_mib_s', 'device MiB/s written')):
    print(f'| {name} | ' + ' | '.join(str(o.get(k, '-')) for o in rows) + ' |')
