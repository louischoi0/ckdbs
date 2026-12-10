#!/usr/bin/env python3
"""usage: table.py - markdown tables of every cell in cells.txt (throughput, latch, waits, percentiles) and a small raw copy."""
import json, glob, sys, os, shutil
sys.path.insert(0, '/home/ukjin/bench-runs/g1796875733972')
R = '/home/ukjin/bench-runs/g1796882317000'
rows = []
lines = []
for f, idle in (('cells.txt', 0), ('cells_idle.txt', 90)):
    if os.path.exists(R + '/' + f): lines += [(l, idle) for l in open(R + '/' + f)]
for line, idle in lines:
    case, b, d = line.split()
    reps = sorted(glob.glob(d + '/' + case + '/rep*'))
    if not reps: continue
    p = reps[-1]
    dr = json.load(open(p + '/driver.json')); co = json.load(open(p + '/collect.json')); hl = json.load(open(p + '/host_load.json'))
    s, e = co['engine_start'], co['engine_end']
    m1 = {r[1]: r[2] for r in e['meta']}; m0 = {r[1]: r[2] for r in s['meta']}
    def dm(k):
        try: return int(m1[k]) - int(m0.get(k, 0))
        except Exception: return 0
    win = dr['measure_s']; tps = dr['throughput']['tpm'] / 60; n = tps * win
    cpu = (co['os_end']['cpu']['usage_usec'] - co['os_start']['cpu']['usage_usec']) / 1e6
    w0 = {}; w1 = {}
    for src, dst in ((s['wait_stats'], w0), (e['wait_stats'], w1)):
        for r in src:
            if r[0] is None: continue
            dst[r[1]] = dst.get(r[1], 0) + r[4]
    waits = {k: (w1[k] - w0.get(k, 0)) / n for k in w1}
    rows.append(dict(case=case[:5] + (' idle 90' if idle else ''), b=b, series=dr['series']['tps_1s'], probe_w=hl['device_probe']['us_per_write'], run=os.path.basename(d), tps=tps, nopm=dr['throughput']['nopm'], cpu=cpu, cpu_tx=cpu * 1e6 / n,
                     ftw=dm('contention_frame_table_wait_us') / 1e6, ftn=dm('contention_frame_table_waits') / 1e6, ftp=dm('contention_frame_table_parks'),
                     pl=dm('contention_page_latch_waits') / 1e6, probe=hl['device_probe']['syncs'], aborts=sum(dr['aborts'].values()), failed=dr['failed'],
                     checks=all(c['ok'] for c in json.load(open(p + '/checks.json'))), tx=dr['tx'], waits=waits, hits=dm('pool_hits'), misses=dm('pool_misses')))
    out = f"{R}/raw/{case[:5]}-{'idle90-' if idle else ''}{b}-{os.path.basename(d)}"; os.makedirs(out, exist_ok=True)
    for f in ('driver.json', 'checks.json', 'host_load.json', 'settings.json', 'version.txt'):
        if os.path.exists(p + '/' + f): shutil.copy(p + '/' + f, out)
    json.dump({'meta_start': s['meta'], 'meta_end': e['meta'], 'wait_stats_start': s['wait_stats'], 'wait_stats_end': e['wait_stats'],
               'commit_wait_spans_start': s['commit_wait_spans'], 'commit_wait_spans_end': e['commit_wait_spans'],
               'os_start': co['os_start'], 'os_end': co['os_end']}, open(out + '/collect-ends.json', 'w'))
print('| cell | binary | run | TPS | NOPM | server CPU s | CPU us/tx | frame-table wait s | waits M | parks | page-latch waits M | probe syncs/2 s | probe us/write | aborts | failed | checks |')
print('|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|')
for r in rows:
    print(f"| {r['case']} | {r['b']} | `{r['run']}` | {r['tps']:,.0f} | {r['nopm']:,.0f} | {r['cpu']:.0f} | {r['cpu_tx']:.0f} | {r['ftw']:.1f} | {r['ftn']:.1f} | {r['ftp']:,} | {r['pl']:.2f} | {r['probe']:,} | {r['probe_w']:,.0f} | {r['aborts']} | {r['failed']} | {'true' if r['checks'] else 'FALSE'} |")
print()
print('| cell | binary | transaction | commits | mean | p50 | p90 | p95 | p99 | p99.9 | max |')
print('|---|---|---|---|---|---|---|---|---|---|---|')
for r in rows:
    for k, v in r['tx'].items():
        print(f"| {r['case']} | {r['b']} | {k} | {v['commits']:,} | {v['mean_ms']:.2f} | {v['p50_ms']:.2f} | {v['p90_ms']:.2f} | {v['p95_ms']:.2f} | {v['p99_ms']:.2f} | {v['p999_ms']:.1f} | {v['max_ms']:.0f} |")
print()
keys = sorted({k for r in rows for k, v in r['waits'].items() if v >= 5 and not k.startswith('idle')})
print('| cell | binary | ' + ' | '.join(keys) + ' |')
print('|---|---|' + '---|' * len(keys))
for r in rows:
    print(f"| {r['case']} | {r['b']} | " + ' | '.join(f"{r['waits'].get(k, 0):,.0f}" for k in keys) + ' |')
print()
print('| cell | binary | run | TPS by 30 s of the window |')
print('|---|---|---|---|')
for r in rows:
    sr = r['series']
    print(f"| {r['case']} | {r['b']} | `{r['run']}` | " + ', '.join(f"{sum(sr[i:i+30])/len(sr[i:i+30]):,.0f}" for i in range(0, len(sr), 30)) + ' |')
