#!/usr/bin/env python3
"""KEY-AA-001-S6, second session: what the short types' p99 follows across the ten reps.

Reads <D>/run/ap.summary.json (k4_ap.py's). Prints the reps in order of commit wait a commit with each short type's
p99, and Spearman's rank correlation of each p99 with the rep's commit wait a commit, its device write time, its
Delivery ratio, its throughput and its lock wait a commit - over all ten reps, over the six of the opening commit's
binary and over the four of the closing commit's.

usage: k5_follow.py <D>
"""
import json
import sys

D = sys.argv[1]
R = json.load(open(f'{D}/run/ap.summary.json'))['reps']
ARM = {l: ('A, arm P' if l.startswith('AP') else 'A, arm M' if l.startswith('A') else 'B, arm M') for l in R}
SHORT = (('new_order', 'NewOrder'), ('payment', 'Payment'), ('order_status', 'OrderStatus'), ('stock_level', 'StockLevel'))


def rank(v):
    o = sorted(range(len(v)), key=lambda i: v[i])
    r = [0.0] * len(v)
    i = 0
    while i < len(o):
        j = i
        while j + 1 < len(o) and v[o[j + 1]] == v[o[i]]:
            j += 1
        for k in range(i, j + 1):
            r[o[k]] = (i + j) / 2 + 1
        i = j + 1
    return r


def spearman(x, y):
    rx, ry = rank(x), rank(y)
    n = len(x)
    mx, my = sum(rx) / n, sum(ry) / n
    sxy = sum((a - mx) * (b - my) for a, b in zip(rx, ry))
    sxx = sum((a - mx) ** 2 for a in rx)
    syy = sum((b - my) ** 2 for b in ry)
    return sxy / (sxx * syy) ** 0.5


labels = sorted(R, key=lambda l: R[l]['wait_us_a_commit']['Commit'])
print('| rep | binary, arm | `ash_interval_ms` | commit wait a commit | device, a write | Delivery completed / queued | NOPM | NewOrder p99 | Payment p99 | OrderStatus p99 | StockLevel p99 |')
print('|' + ' --- |' * 11)
for l in labels:
    r = R[l]
    cfg = '100 ms' if 'ash' in r else '1,000 ms'
    print(f"| {l} | {ARM[l]} | {cfg} | {r['wait_us_a_commit']['Commit']:,.0f} µs | {r['device_ms_a_write']:.3f} ms | {r['delivery_ratio']:.3f} | "
          f"{r['nopm']:,.0f} NOPM | " + ' | '.join(f"{r['tx'][t]['p99_ms']:.2f} ms" for t, _ in SHORT) + ' |')
print()
xs = (('commit wait a commit', lambda r: r['wait_us_a_commit']['Commit']), ('device, a write', lambda r: r['device_ms_a_write']),
      ('Delivery completed / queued', lambda r: r['delivery_ratio']), ('commits a second', lambda r: r['tps']),
      ('lock wait a commit', lambda r: r['wait_us_a_commit']['Application']))
for title, sel in (('all ten reps', list(R)), ("the opening commit's six (arm M and arm P)", [l for l in R if l.startswith('A')]),
                   ("the closing commit's four", [l for l in R if l.startswith('B')])):
    print(f'Spearman rank correlation, {title} (n = {len(sel)}):')
    print('| p99 of | ' + ' | '.join(n for n, _ in xs) + ' |')
    print('|' + ' --- |' * (len(xs) + 1))
    for t, name in SHORT:
        y = [R[l]['tx'][t]['p99_ms'] for l in sel]
        print(f'| {name} | ' + ' | '.join(f'{spearman([f(R[l]) for l in sel], y):+.2f}' for _, f in xs) + ' |')
    y = [R[l]['wait_us_a_commit']['Commit'] for l in sel]
    print('| (commit wait a commit) | ' + ' | '.join(f'{spearman([f(R[l]) for l in sel], y):+.2f}' for _, f in xs) + ' |')
    print()
