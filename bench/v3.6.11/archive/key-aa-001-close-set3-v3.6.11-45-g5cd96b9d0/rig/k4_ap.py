#!/usr/bin/env python3
"""KEY-AA-001-S6, second session: set 3's arm P reps on the opening commit (AP5, AP6) read beside the close's eight
reps, with what the first analysis did not read from them (checkpoints in the window, the 1 s series' stall seconds,
the log bytes a commit, core 1's commit spans from sys.meta). Computations are analyze_ab.py's where it has them.

usage: k4_ap.py <D>   reads <D>/log/ab.runs and <D>/log/ap.runs; writes <D>/run/ap.summary.json and prints tables.
"""
import collections
import json
import os
import statistics
import sys
import time

D = sys.argv[1]
CASE = 'DBC-C02-ICR-KDS-0013'
TYPES = ('new_order', 'payment', 'order_status', 'stock_level', 'delivery')
MONO_OFF_US = int(1796048078.1752 * 1e6)  # analyze_ab.py's, read 2026-12-04 18:56 UTC
mono_now = int((time.time() - time.clock_gettime(time.CLOCK_MONOTONIC)) * 1e6)

runs = []
for f in ('ab.runs', 'ap.runs'):
    p = f'{D}/log/{f}'
    if os.path.exists(p):
        runs += [l.split() for l in open(p) if l.strip()]

R = {}
for label, run in runs:
    d = f'{run}/{CASE}/rep1'
    if not os.path.exists(f'{d}/driver.json'):
        print(f'== {label}: no driver.json under {run}')
        continue
    dr = json.load(open(f'{d}/driver.json'))
    c = json.load(open(f'{d}/collect.json'))
    h = json.load(open(f'{d}/host_load.json'))
    chk = json.load(open(f'{d}/checks.json')) if os.path.exists(f'{d}/checks.json') else None
    tx, inp, s = dr['tx'], dr['inputs'], dr['series']
    secs = (dr['window']['end_unix_ns'] - dr['window']['start_unix_ns']) / 1e9
    commits = sum(tx[t]['commits'] for t in TYPES)
    r = {'run': run, 'nopm': dr['throughput']['nopm'], 'tps': round(commits / secs, 1), 'commits': commits,
         'failed': dr['failed'], 'serialization': dr['aborts']['serialization'],
         'tx': {t: {k: tx[t][k] for k in ('commits', 'p50_ms', 'p90_ms', 'p95_ms', 'p99_ms', 'p999_ms', 'max_ms')} for t in TYPES},
         'delivery_ratio': round(tx['delivery']['commits'] / inp['deliveries_queued'], 3),
         'delivery_queued': inp['deliveries_queued'], 'delivery_queue_end': s['delivery_queue_1s'][-1],
         'purge': dr.get('purge'), 'guard': h.get('guard'), 'loadavg': h.get('loadavg'),
         'checks_ok': None if chk is None else all(x.get('ok') for x in chk) if isinstance(chk, list) else chk}
    rs0 = {x[1]: x for x in c['engine_start']['relation_stats']}
    rs1 = {x[1]: x for x in c['engine_end']['relation_stats']}
    a, b = rs0['oc_new_order'], rs1['oc_new_order']
    r['oc_new_order'] = {'deletes': b[2] - a[2], 'purged': b[3] - a[3], 'delete_marked_start': a[2] - a[3],
                         'delete_marked_end': b[2] - b[3], 'leaves_start': a[8], 'leaves_end': b[8],
                         'lock_waits': b[4] - a[4], 'lock_wait_s': round((b[5] - a[5]) / 1e6, 1)}
    w0 = collections.Counter()
    w1 = collections.Counter()
    for x in c['engine_start']['wait_stats']:
        if x[0] is not None:
            w0[x[2]] += x[4]
    for x in c['engine_end']['wait_stats']:
        if x[0] is not None:
            w1[x[2]] += x[4]
    r['wait_us_a_commit'] = {k: round((w1[k] - w0[k]) / commits, 1) for k in w1}
    cpu = c['os_end']['cpu']['usage_usec'] - c['os_start']['cpu']['usage_usec']
    r['server_cpu_us_a_commit'] = round(cpu / commits, 1)
    dk0, dk1 = c['os_start']['disk'], c['os_end']['disk']
    wr = dk1['writes'] - dk0['writes']
    r['device_ms_a_write'] = round((dk1['write_ms'] - dk0['write_ms']) / max(wr, 1), 3)
    r['device_write_gib'] = round((dk1['write_sectors'] - dk0['write_sectors']) * 512 / 2**30, 2)
    ms = {(x[0], x[1]): x[2] for x in c['engine_start']['meta']}
    me = {(x[0], x[1]): x[2] for x in c['engine_end']['meta']}

    def dm(sec, key):
        return int(me[(sec, key)]) - int(ms.get((sec, key), 0))

    r['log_bytes_a_commit'] = round(dm('wal', 'wal_append_lsn') / commits)
    n = dm('commit_wait', 'cwf_commits')
    r['core1_spans_us_a_commit'] = {k: round(dm('commit_wait', f'cwf_{k}_us') / n, 1)
                                    for k in ('w1_drain', 'w2_flush', 'w3_sync_wait', 'w4_sync', 'w5_resume')}
    r['core1_commits_a_releasing_sync'] = round(n / dm('commit_wait', 'cwf_releasing_syncs'), 3)
    seen = {(x[0], x[1]) for x in c['engine_start']['checkpoints']}
    new = [x for x in c['engine_end']['checkpoints'] if (x[0], x[1]) not in seen]
    dur = [x[2] for x in new]
    r['checkpoints'] = {'runs': len(new), 'dur_sum_s': round(sum(dur) / 1e6, 2), 'dur_median_ms': round(statistics.median(dur) / 1e3),
                        'over_1s': sum(1 for x in dur if x > 1e6), 'pages': sum(x[3] for x in new),
                        'log_wait_s': round(sum(x[5] for x in new) / 1e6, 2), 'data_wait_s': round(sum(x[6] for x in new) / 1e6, 2)}
    t = s['tps_1s']
    med = statistics.median(t)
    r['tps_1s'] = {'median': med, 'secs_under_half_median': sum(1 for v in t if v < 0.5 * med),
                   'secs_under_quarter_median': sum(1 for v in t if v < 0.25 * med)}
    ashp = f'{D}/run/ash.{label}.jsonl'
    if os.path.exists(ashp) and os.path.getsize(ashp):
        rows = [json.loads(l) for l in open(ashp)]
        top = max(x[0] for x in rows)
        lo = dr['window']['start_unix_ns'] // 1000 - MONO_OFF_US
        hi = dr['window']['end_unix_ns'] // 1000 - MONO_OFF_US
        win = [x for x in rows if lo < x[0] <= hi]
        ses = [x for x in win if x[2] == 'session']

        def share(ev, us):
            return round(100 * sum(1 for x in ses if x[4] == ev and x[7] is not None and x[7] >= us) / len(ses), 2)

        byc = collections.Counter(x[5] for x in win)
        r['ash'] = {'read': len(rows), 'in_window': len(win), 'session': len(ses), 'late': sum(1 for x in win if x[6]),
                    'last_after_window_s': round((top - hi) / 1e6, 2),
                    'commit>=10ms': share('commit.wal_flush', 10000), 'commit>=20ms': share('commit.wal_flush', 20000),
                    'lock>=10ms': share('app.lock_wait', 10000), 'lock>=20ms': share('app.lock_wait', 20000),
                    'share_by_class': {k: round(100 * v / len(win), 1) for k, v in byc.most_common()}}
    R[label] = r

json.dump({'mono_off_us_used': MONO_OFF_US, 'mono_off_us_now': mono_now, 'reps': R}, open(f'{D}/run/ap.summary.json', 'w'), indent=1)
print(f'monotonic offset used {MONO_OFF_US}, read now {mono_now}, difference {(mono_now - MONO_OFF_US) / 1e3:.1f} ms')

order = [l for l in ('A2', 'A4', 'AP5', 'AP6', 'B2', 'B4', 'A1', 'A3', 'B1', 'B3') if l in R]
ARM = {l: ('A, arm P' if l.startswith('AP') else 'A, arm M' if l.startswith('A') else 'B, arm M') for l in R}


def row(name, f):
    print(f'| {name} | ' + ' | '.join(f(R[l]) for l in order) + ' |')


def ash(r, f):
    return f(r['ash']) if 'ash' in r else 'not read'


print('| figure | ' + ' | '.join(order) + ' |')
print('|' + ' --- |' * (len(order) + 1))
print('| binary, arm | ' + ' | '.join(ARM[l] for l in order) + ' |')
row('`ash_interval_ms`', lambda r: '100 ms' if 'ash' in r else '1,000 ms')
row('NOPM', lambda r: f"{r['nopm']:,.0f} NOPM")
row('commits, all types', lambda r: f"{r['tps']:,.1f} tps")
row('Delivery completed / queued', lambda r: f"{r['tx']['delivery']['commits']:,} / {r['delivery_queued']:,} deliveries = {r['delivery_ratio']:.3f}")
row('Delivery queue at the end', lambda r: f"{r['delivery_queue_end']:,} queued")
row('failed / serialization aborts', lambda r: f"{r['failed']} failed / {r['serialization']} aborts")
names = {'new_order': 'NewOrder', 'payment': 'Payment', 'order_status': 'OrderStatus', 'stock_level': 'StockLevel', 'delivery': 'Delivery'}
for t in TYPES:
    row(f'{names[t]} commits', lambda r, t=t: f"{r['tx'][t]['commits']:,} commits")
    for k, kn in (('p50_ms', 'p50'), ('p90_ms', 'p90'), ('p95_ms', 'p95'), ('p99_ms', 'p99'), ('p999_ms', 'p99.9'), ('max_ms', 'max')):
        if t == 'delivery':
            row(f'{names[t]} {kn}', lambda r, t=t, k=k: f"{r['tx'][t][k] / 1e3:.2f} s")
        else:
            row(f'{names[t]} {kn}', lambda r, t=t, k=k: f"{r['tx'][t][k]:.2f} ms")
for cls, nm in (('Commit', 'commit wait a commit (`commit.wal_flush`)'), ('Application', 'lock wait a commit (`app.lock_wait`)'), ('CPU', 'CPU a commit (`cpu.on_cpu`)'),
                ('Scheduler', 'Scheduler a commit'), ('System I/O', 'System I/O a commit'), ('User I/O', 'User I/O a commit')):
    row(nm, lambda r, cls=cls: f"{r['wait_us_a_commit'].get(cls, 0):,.1f} µs")
row('server CPU a commit', lambda r: f"{r['server_cpu_us_a_commit']:,.1f} µs")
row('device, a write', lambda r: f"{r['device_ms_a_write']:.3f} ms")
row('device, written', lambda r: f"{r['device_write_gib']:.2f} GiB")
row('log bytes a commit', lambda r: f"{r['log_bytes_a_commit']:,} bytes")
row('core 1: `w3_sync_wait` + `w4_sync` a commit', lambda r: f"{r['core1_spans_us_a_commit']['w3_sync_wait'] + r['core1_spans_us_a_commit']['w4_sync']:,.0f} µs")
row('core 1: commits a releasing sync', lambda r: f"{r['core1_commits_a_releasing_sync']:.3f} commits")
row('checkpoints in the window', lambda r: f"{r['checkpoints']['runs']} runs")
row('checkpoints, summed duration', lambda r: f"{r['checkpoints']['dur_sum_s']:.2f} s")
row('checkpoints, median duration', lambda r: f"{r['checkpoints']['dur_median_ms']:,} ms")
row('checkpoints over 1 s', lambda r: f"{r['checkpoints']['over_1s']} runs")
row('checkpoint pages flushed', lambda r: f"{r['checkpoints']['pages']:,} pages")
row('seconds under half the median commits a second', lambda r: f"{r['tps_1s']['secs_under_half_median']} s of 210")
row('`oc_new_order` deletes / retired (`purged`)', lambda r: f"{r['oc_new_order']['deletes']:,} / {r['oc_new_order']['purged']:,} rows")
row('delete-marked at start / end', lambda r: f"{r['oc_new_order']['delete_marked_start']:,} / {r['oc_new_order']['delete_marked_end']:,} rows")
row('leaves at start / end', lambda r: f"{r['oc_new_order']['leaves_start']:,} / {r['oc_new_order']['leaves_end']:,} leaves")
row('`oc_new_order` lock waits, time', lambda r: f"{r['oc_new_order']['lock_waits']:,} waits, {r['oc_new_order']['lock_wait_s']:.1f} s")
row('ASH: samples in the window / read / late', lambda r: ash(r, lambda a: f"{a['in_window']:,} / {a['read']:,} / {a['late']} samples"))
row('ASH: last sample read, after the window', lambda r: ash(r, lambda a: f"{a['last_after_window_s']:.2f} s"))
for cls in ('Commit', 'Application', 'CPU', 'System I/O', 'User I/O'):
    row(f'ASH: {cls} share', lambda r, cls=cls: ash(r, lambda a: f"{a['share_by_class'].get(cls, 0.0):.1f} %"))
row('ASH: in `commit.wal_flush` for 10 ms or more, of session samples', lambda r: ash(r, lambda a: f"{a['commit>=10ms']:.2f} %"))
row('ASH: in `commit.wal_flush` for 20 ms or more', lambda r: ash(r, lambda a: f"{a['commit>=20ms']:.2f} %"))
row('ASH: in `app.lock_wait` for 10 ms or more', lambda r: ash(r, lambda a: f"{a['lock>=10ms']:.2f} %"))
row('ASH: in `app.lock_wait` for 20 ms or more', lambda r: ash(r, lambda a: f"{a['lock>=20ms']:.2f} %"))
row('guard: foreign CPU', lambda r: f"{r['guard']['foreign_cpu_cores']} cores" if isinstance(r['guard'], dict) and 'foreign_cpu_cores' in r['guard'] else json.dumps(r['guard'])[:80])
row('1-min load at the rep\'s start', lambda r: f"{r['loadavg'][0] if isinstance(r['loadavg'], list) else r['loadavg']} tasks")
row('the four consistency conditions', lambda r: 'passed' if r['checks_ok'] is True else str(r['checks_ok']))
for l in order:
    if R[l].get('purge'):
        print(l, 'purge session:', R[l]['purge'])
