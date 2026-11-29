#!/usr/bin/env python3
"""Slow-mode rounds (p99 over 5 ms) of the group cells, both passes pooled, with Fisher's exact test."""
import glob, json
from math import comb

def fisher(a, na, b, nb):
    # two-sided exact p for a/na vs b/nb
    n, k = na + nb, a + b
    def p(x):
        return comb(k, x) * comb(n - k, na - x) / comb(n, na)
    p0 = p(a)
    return sum(p(x) for x in range(max(0, k - nb), min(k, na) + 1) if p(x) <= p0 + 1e-12)

res = {}
for root in ('out', 'out-grp'):
    for c in ('upd-4c-group', 'insert-4c-1000'):
        for arm in ('old', 'new'):
            for f in glob.glob(f'{root}/r*-{c}-{arm}.json'):
                d = json.load(open(f))
                slow = d['lat_ns']['p99'] > 5_000_000
                s = res.setdefault((c, arm), [0, 0])
                s[0] += slow
                s[1] += 1
tot = {'old': [0, 0], 'new': [0, 0]}
for (c, arm), (a, n) in sorted(res.items()):
    tot[arm][0] += a
    tot[arm][1] += n
print("| cell | OLD slow rounds | NEW slow rounds | Fisher exact p (two-sided) |")
print("|---|---|---|---|")
for c in ('upd-4c-group', 'insert-4c-1000'):
    o, n = res[(c, 'old')], res[(c, 'new')]
    print(f"| {c} | {o[0]} of {o[1]} | {n[0]} of {n[1]} | {fisher(o[0], o[1], n[0], n[1]):.2f} |")
o, n = tot['old'], tot['new']
print(f"| both | {o[0]} of {o[1]} | {n[0]} of {n[1]} | {fisher(o[0], o[1], n[0], n[1]):.2f} |")
