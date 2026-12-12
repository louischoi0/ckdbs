#!/usr/bin/env python3
"""usage: agg.py - reads runs.py's JSON lines (runs.jsonl) and prints per-cell rows, per-arm medians/spreads and the
H2 reading: NOPM median of an arm below the base's by more than the base's rep spread (max - min), or any type's p99
above the base's median by more than the base's rep spread of that p99."""
import json, sys, statistics as st, collections
R = '/home/ukjin/bench-runs/g1797039999921'
rows = [json.loads(l) for l in open(R + '/runs.jsonl') if l.startswith('{')]
by = collections.defaultdict(list)
print('| # | case | arm | stamp | NOPM | probe syncs/2 s | p50 ms NO/PAY · p99 ms NO/PAY/OS/DEL/SL | runs | by volume | >15 s | max run ms | lost ticks | in-run c/s | outside c/s |')
print('|---|---|---|---|---|---|---|---|---|---|---|---|---|---|')
for i, r in enumerate(rows, 1):
    if 'err' in r: print('|', i, '|', r['case'], '|', r['arm'], '| ERR', r['err']); continue
    by[(r['case'], r['arm'])].append(r)
    t = r['tx']; ro = r.get('runs_overlapping', {}); rr = r.get('runs', {})
    p99 = f"{t['new_order'][0]:.1f}/{t['payment'][0]:.1f} · " + '/'.join(f"{t[k][2]:.0f}" for k in ('new_order', 'payment', 'order_status', 'delivery', 'stock_level'))
    print(f"| {i} | {r['case']} | {r['arm']} | {r['stamp']} | {r['nopm']:,} | {(r.get('device_probe') or {}).get('syncs')} | {p99} | {ro.get('n')} | {ro.get('by_volume')} | {ro.get('over_15000')} | {ro.get('wall_ms_max')} | {ro.get('lost_ticks')} | {rr.get('commits_s_in_run')} | {rr.get('commits_s_outside')} |")
print()
for case in sorted({k[0] for k in by}):
    base = by.get((case, 'A'), [])
    for arm in sorted({k[1] for k in by if k[0] == case}):
        v = by[(case, arm)]; n = [r['nopm'] for r in v]
        line = f"{case} {arm}: n={len(v)} NOPM {sorted(n)} median {st.median(n):,.0f} spread {max(n)-min(n):,}"
        line += f" | runs>15s {sum(r['runs_overlapping']['over_15000'] for r in v)} lost ticks {sum(r['runs_overlapping']['lost_ticks'] for r in v)} by_volume {sum(r['runs_overlapping']['by_volume'] for r in v)} of {sum(r['runs_overlapping']['n'] for r in v)} runs"
        print(line)
        for ty in ('new_order', 'payment', 'order_status', 'delivery', 'stock_level'):
            for qi, q in ((0, 'p50'), (2, 'p99'), (3, 'p99.9')):
                x = [r['tx'][ty][qi] for r in v]
                s = f"   {ty} {q}: {[round(y,1) for y in x]} median {st.median(x):.1f}"
                if base and arm != 'A':
                    b = [r['tx'][ty][qi] for r in base]
                    s += f" | base median {st.median(b):.1f} spread {max(b)-min(b):.1f} delta {st.median(x)-st.median(b):+.1f}" + ("  ** over base spread" if q == 'p99' and st.median(x) - st.median(b) > max(b) - min(b) else '')
                print(s)
        if base and arm != 'A':
            b = [r['nopm'] for r in base]
            d = st.median(n) - st.median(b)
            print(f"   NOPM delta vs base median {d:+,.0f} ({100*d/st.median(b):+.1f} %), base spread {max(b)-min(b):,} -> " + ("REFUTING (falls by more than base spread)" if -d > max(b) - min(b) else "inside base spread or above"))
