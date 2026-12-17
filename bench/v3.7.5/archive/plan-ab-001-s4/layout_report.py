#!/usr/bin/env python3
"""The layout passes' tables: `layout_report.py layouts.json [more.json ...]`

Per cell and metric, each arm over every run (one a layout a pass): the median
and range, B's median against A's, the side of A's range it lies on, and the
two-sided p of a permutation test on the difference of the arms' means, the
layout's two runs averaged first so a layout is one observation.
"""
import collections
import json
import random
import statistics
import sys

UNITS = {"tps": "tps", "p50": "µs", "p99": "µs", "cpu_us": "µs"}
runs = [r for path in sys.argv[1:] for r in json.load(open(path))["runs"]]


def permutation(a, b, n=20000):
    rng, pool = random.Random(1), a + b
    seen = abs(statistics.fmean(b) - statistics.fmean(a))
    hits = 0
    for _ in range(n):
        rng.shuffle(pool)
        hits += abs(statistics.fmean(pool[len(a):]) - statistics.fmean(pool[:len(a)])) >= seen
    return hits / n


for metric, unit in UNITS.items():
    print(f"\n| {metric} | A: median (range) | B: median (range) | B / A | against A's range | p |")
    print("|---|---|---|---|---|---|")
    for cell in runs[0]["cells"]:
        by = {x: collections.defaultdict(list) for x in "AB"}
        for r in runs:
            by[r["arm"][0]][r["arm"]].append(r["cells"][cell][metric])
        a, b = ([v for vs in by[x].values() for v in vs] for x in "AB")
        ma, mb = statistics.median(a), statistics.median(b)
        side = "inside" if min(a) <= mb <= max(a) else "above" if mb > max(a) else "below"
        p = permutation(*([statistics.fmean(v) for v in by[x].values()] for x in "AB"))
        f = (lambda v: f"{v:,.0f}") if metric == "tps" else (lambda v: f"{v:,.2f}")
        print(f"| {cell} | {f(ma)} ({f(min(a))} to {f(max(a))}) {unit} | {f(mb)} ({f(min(b))} to "
              f"{f(max(b))}) {unit} | {100 * (mb / ma - 1):+.1f} % | {side} | {p:.2f} |")
