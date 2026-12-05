#!/usr/bin/env python3
"""Per rep: sys.meta numeric deltas over the window (end less start), the
checkpoints that ran in it, and the 1 s tps series' stall seconds.

usage: k2_meta.py <ab.runs> [pattern ...]
"""
import json
import re
import statistics
import sys

runs = [l.split() for l in open(sys.argv[1]) if l.strip()]
pats = [re.compile(p) for p in sys.argv[2:]] or [re.compile('wal|log|sync|commit|checkpoint|retire|flush|group')]

meta = {}
ckpt = {}
series = {}
commits = {}
for name, path in runs:
    rep = f'{path}/DBC-C02-ICR-KDS-0013/rep1'
    c = json.load(open(f'{rep}/collect.json'))
    d = json.load(open(f'{rep}/driver.json'))
    s = {(r[0], r[1]): r[2] for r in c['engine_start']['meta']}
    e = {(r[0], r[1]): r[2] for r in c['engine_end']['meta']}
    delta = {}
    for k, v in e.items():
        try:
            delta[k] = int(v) - int(s.get(k, 0))
        except (TypeError, ValueError):
            continue
    meta[name] = delta
    ckpt[name] = (c['engine_start']['checkpoints'], c['engine_end']['checkpoints'])
    series[name] = d['series']
    commits[name] = sum(t['commits'] for t in d['tx'].values())

names = [n for n, _ in runs]
keys = sorted({k for n in names for k in meta[n]})
print('| section.key | ' + ' | '.join(names) + ' |')
for k in keys:
    full = f'{k[0]}.{k[1]}'
    if not any(p.search(full) for p in pats):
        continue
    vals = [meta[n].get(k) for n in names]
    if all(v in (0, None) for v in vals):
        continue
    print(f'| {full} | ' + ' | '.join('-' if v is None else f'{v:,}' for v in vals) + ' |')

print()
print('commits in window:', {n: commits[n] for n in names})
print()
for n in names:
    t = series[n]['tps_1s']
    med = statistics.median(t)
    low = [i for i, v in enumerate(t) if v < 0.5 * med]
    low25 = [i for i, v in enumerate(t) if v < 0.25 * med]
    print(f'{n}: tps_1s median {med:.0f} min {min(t)} max {max(t)}; seconds under 50 % of median: {len(low)} at {low}; under 25 %: {len(low25)}')
print()
for n in names:
    s, e = ckpt[n]
    seen = {(r[0], r[1]) for r in s}
    new = [r for r in e if (r[0], r[1]) not in seen]
    print(n, 'checkpoints at start', len(s), 'at end', len(e), 'first new', new[0] if new else None, 'last', e[-1])
