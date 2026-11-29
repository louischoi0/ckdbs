#!/usr/bin/env python3
"""Wait-event shares per operation: median over rounds of each event's total (all cores) / ops."""
import glob, json, statistics as st

sets = [('out', 'select-1c-1000'), ('out', 'upd-1c-1000'), ('out', 'upd-4c-relaxed'), ('out-grp', 'upd-4c-group'),
        ('out-grp', 'insert-4c-1000'), ('out-hot', 'hot-4c-relaxed'), ('out-hot', 'hot-8c-relaxed')]
print("| cell | arm | client mean per op | commit.wal_flush per op | app.lock_wait per op | sched.run_queue per op | idle.* per op (all cores; not a statement's wait) |")
print("|---|---|---|---|---|---|---|")
for root, c in sets:
    for arm in ('old', 'new'):
        acc = {'commit.wal_flush': [], 'app.lock_wait': [], 'sched.run_queue': [], 'idle': [], 'mean': []}
        for f in glob.glob(f'{root}/r*-{c}-{arm}.json'):
            d = json.load(open(f))
            n = d['lat_ns']['ops']
            t = {}
            for r in d['wait_stats']['rows']:
                if r[0] is None:
                    k = 'idle' if r[1].startswith('idle') else r[1]
                    t[k] = t.get(k, 0) + int(r[4])
            for k in ('commit.wal_flush', 'app.lock_wait', 'sched.run_queue', 'idle'):
                acc[k].append(t.get(k, 0) / n)
            acc['mean'].append(d['lat_ns']['mean'] / 1000)
        m = lambda k: st.median(acc[k])
        print(f"| {c} | {arm.upper()} | {m('mean'):.1f} us | {m('commit.wal_flush'):.2f} us | {m('app.lock_wait'):.2f} us | {m('sched.run_queue'):.2f} us | {m('idle'):.1f} us |")
