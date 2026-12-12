#!/usr/bin/env python3
"""Fills the results file, the order's S3 text and the Submission from the cells: the second C01 pair's sentence,
the count of runs at the defaults, the tables. Run after runs.py and table.py wrote runs.jsonl and tables.md."""
import json, subprocess, datetime
R = '/home/ukjin/bench-runs/g1797033636885'
W = '/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r6'
rows = [json.loads(l) for l in open(R + '/runs.jsonl') if l.startswith('{')]
b = [o for o in rows if o['arm'] == 'B']
bvol = sum(o['runs_overlapping']['by_volume'] for o in b); bn = sum(o['runs_overlapping']['n'] for o in b)
BVOL = f"{bvol} of {bn}"
p2 = [o for o in rows[6:] if o['case'] == 'DBC01']
if len(p2) == 2:
    pb = next(o for o in p2 if o['arm'] == 'B'); pa = next(o for o in p2 if o['arm'] == 'A')
    d = 100 * (pb['nopm'] / pa['nopm'] - 1)
    ratio = lambda o: o['runs']['commits_s_window'] / o['runs']['commits_s_outside'] if o['runs'].get('commits_s_outside') else float('nan')
    P2 = (f"C01 pair 2 (B then A) {pa['nopm']:,} against **{pb['nopm']:,}** ({d:+.1f} %; probes "
          f"{pa['device_probe']['syncs']:,} and {pb['device_probe']['syncs']:,} syncs in 2 s, within-cell ratios "
          f"{ratio(pa):.3f} and {ratio(pb):.3f});")
else:
    P2 = "C01 pair 2: not executed;"
def col(o): return f"{o['case'][1:]} {o['arm']}"
def g(o, *ks):
    for k in ks: o = o[k]
    return o
lines = ['  | | ' + ' | '.join(col(o) for o in rows) + ' |', '  |---' * (len(rows) + 1) + '|']
def row(name, f): lines.append(f'  | {name} | ' + ' | '.join(str(f(o)) for o in rows) + ' |')
row('NOPM', lambda o: f"{o['nopm']:,}")
row('TPS', lambda o: f"{o['tps']:.0f}")
row('probe, syncs in 2 s', lambda o: f"{o['device_probe']['syncs']:,}")
row('runs overlapping the window', lambda o: g(o, 'runs_overlapping', 'n'))
row('asked for by volume', lambda o: g(o, 'runs_overlapping', 'by_volume'))
row('start to start, s, p50', lambda o: g(o, 'runs_overlapping', 'start_gap_s_min_p50_max')[1])
row('run wall, ms, p50 / max (all overlapping)', lambda o: f"{g(o, 'runs', 'wall_ms_min_p50_p90_max')[1]:,} / {g(o, 'runs_overlapping', 'wall_ms_max'):,}")
row('runs over 15 s', lambda o: g(o, 'runs_overlapping', 'over_15000'))
row('lost ticks', lambda o: g(o, 'runs_overlapping', 'lost_ticks'))
row('commits/s inside a run', lambda o: g(o, 'runs', 'commits_s_in_run'))
row('commits/s outside a run', lambda o: g(o, 'runs', 'commits_s_outside'))
row('NewOrder p50 / p99 / p99.9, ms', lambda o: f"{o['tx']['new_order'][0]:.2f} / {o['tx']['new_order'][2]:.1f} / {o['tx']['new_order'][3]:.0f}")
row('Payment p99, ms', lambda o: f"{o['tx']['payment'][2]:.1f}")
row('Delivery p99, ms', lambda o: f"{o['tx']['delivery'][2]:.1f}")
row('commit.wal_flush, us a transaction', lambda o: o['waits_us_per_tx'].get('commit.wal_flush'))
row('server CPU, us a transaction', lambda o: o['cpu_us_tx'])
SUB = '\n'.join(lines)
now = datetime.datetime.now(datetime.timezone.utc)
NOW = now.strftime('%Y-%m-%d %H:%M UTC')
MIN = f"about {int((now - datetime.datetime(2026, 12, 12, 0, 0, tzinfo=datetime.timezone.utc)).total_seconds() // 60)}"
def fill(path, pairs):
    s = open(path).read()
    for k, v in pairs:
        assert k in s, (path, k)
        s = s.replace(k, v)
    assert '@@' not in s, (path, s[s.index('@@'):s.index('@@') + 30])
    open(path, 'w').write(s); print('filled', path)
fill(W + '/bench/v3.7.3/results-wal-ah-001-s3-v3.7.3-6-gfe8b7a228.md',
     [('0 of 45 runs overlapping the four B windows', f'{BVOL} runs overlapping the B windows'), ('@@P2@@', P2), ('@@TABLES@@', open(R + '/tables.md').read().strip())])
fill(R + '/s3_text.md', [('@@BVOL@@', BVOL), ('@@P2@@', P2)])
fill(W + '/docs/goal-runs/G1797033636885.md', [('@@NOW@@', NOW), ('@@BVOL@@', BVOL), ('@@P2@@', P2), ('@@SUBTABLE@@', SUB), ('@@MIN@@', MIN)])
print(P2); print(BVOL)
