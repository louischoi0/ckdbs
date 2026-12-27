#!/usr/bin/env python3
"""The two JSONs as text: report.py r8.json h4-tmpfs.json h4-nvme.json

R8: the median (range) of an arm's runs; `p` a permutation test over the
eight layouts' means (every split of the 16 into two halves), uncorrected.
"""
import collections
import itertools
import json
import statistics as st
import sys

r8, *h4 = [json.load(open(p)) for p in sys.argv[1:]]
runs = collections.defaultdict(list)
for r in r8["runs"]:
    for cell, v in r["cells"].items():
        runs[cell, r["arm"][0], r["arm"]].append(v)
cells = list(r8["runs"][0]["cells"])


def of(cell, arm, k):
    return [v[k] for (c, a, _), vs in runs.items() if (c, a) == (cell, arm) for v in vs]


def p_value(cell, k):
    layout = lambda arm: [st.mean(v[k] for v in vs) for (c, a, _), vs in runs.items() if (c, a) == (cell, arm)]  # noqa: E731
    a, b = layout("A"), layout("B")
    both, seen = a + b, abs(st.mean(a) - st.mean(b))
    total = sum(both)
    splits = [sum(s) for s in itertools.combinations(both, len(a))]
    return sum(abs(s / len(a) - (total - s) / len(b)) >= seen - 1e-9 for s in splits) / len(splits)


for k in ("tps", "p50", "p99", "cpu_us"):
    print(f"\n{k}: cell | A median (range) | B median (range) | B/A | against A's range | p")
    for c in cells:
        a, b = of(c, "A", k), of(c, "B", k)
        m, n = st.median(a), st.median(b)
        side = "below" if n < min(a) else "above" if n > max(a) else "inside"
        print(f"{c} | {m:,.2f} ({min(a):,} to {max(a):,}) | {n:,.2f} ({min(b):,} to {max(b):,}) | "
              f"{(n / m - 1) * 100:+.1f} % | {side} | {p_value(c, k):.2f}")
print("\npercentiles, medians, us: cell | arm | p0 | p25 | p50 | p95 | p99")
for c in cells:
    for arm in "AB":
        print(c, "|", arm, "|", " | ".join(f"{st.median(of(c, arm, q)):.1f}" for q in ("p0", "p25", "p50", "p95", "p99")))
print("\nrefused", sum(v["refused"] for r in r8["runs"] for v in r["cells"].values()),
      "load", min(r["loadavg"].split()[0] for r in r8["runs"]), max(r["loadavg"].split()[0] for r in r8["runs"]),
      "builds", {r["builds"] for r in r8["runs"]})
for s in r8["sampled"]:
    print("ash", s["arm"], s["waits"]["ash"])
for doc in h4:
    print("\nH4", doc["args"]["wal"], ": case | rows | s, each run | rows/s median (range) | purge s | "
          "writer's longest ms | reader's longest ms | refused")
    by = collections.defaultdict(list)
    for r in doc["runs"]:
        by[r["rows"], r["case"]].append(r)
    top = lambda r, who: r[who]["longest"][0][0] if r[who]["longest"] else 0.5  # noqa: E731
    for (rows, case), rs in sorted(by.items()):
        rate = [r["rows_per_s"] for r in rs]
        print(f"{case} | {rows:,} | {', '.join(str(r['convert_s']) for r in rs)} | {st.median(rate):,.0f} "
              f"({min(rate):,} to {max(rate):,}) | {', '.join(str(r['purge_s']) for r in rs)} | "
              f"{', '.join(str(top(r, 'writer')) for r in rs)} | {', '.join(str(top(r, 'reader')) for r in rs)} | "
              f"{sum(r[w]['refused'] for r in rs for w in ('writer', 'reader'))}")
