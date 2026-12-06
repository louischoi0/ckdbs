#!/usr/bin/env python3
"""SCHED-AA-001-S2: every numeric field of the boundary reads by arm - sys.meta's (section, field), sys.wait_stats'
NULL-core rows and sys.commit_wait_spans' rows summed over cores - as a rate a second, with s2_derive.py's statistic
(d: the blocks' mean B - A in percent of the mean; the relabellings' central 95 %). A sweep to find what moved, not a
bar: 400 fields read at 5 % give about 20 outside by chance. Usage: s2_sweep.py <side dir> ; prints JSON."""
import itertools, json, sys
from pathlib import Path

side = Path(sys.argv[1])
sc = json.load(open(side / "sidecar_s2.json"))
K, ARMS, B = sc["windows"], sc["arms"], sc["boundaries"]
PICKS = list(itertools.combinations(range(4), 2))


def rows(name):
    return [json.loads(l) for l in (side / name).read_text().splitlines() if l.startswith("[")]


def read(i):
    got = {}
    for sec, f, v in rows(f"b{i:02d}_meta.txt"):
        if "_f" in f[-5:] and f.startswith("spk_p5_lat") or f.endswith("_max"):
            continue
        try:
            got[f"meta:{sec}:{f}"] = int(v)
        except ValueError:
            pass
    for r in rows(f"b{i:02d}_wait_stats.txt"):
        if r[0] is None:
            got[f"wait:{r[1]}:count"] = r[3]
            got[f"wait:{r[1]}:us"] = r[4]
    for core, span, count, total, _ in rows(f"b{i:02d}_commit_wait_spans.txt"):
        if core is not None:
            got[f"span:{span}:count"] = got.get(f"span:{span}:count", 0) + count
            got[f"span:{span}:us"] = got.get(f"span:{span}:us", 0) + total
    return got


R = [read(i) for i in range(K + 1)]
dur = [B[i + 1]["meta_wall"] - B[i]["meta_wall"] for i in range(K)]
blocks = K // 4
out = {}
for key in R[K]:
    if any(key not in r for r in R):
        continue
    x = [(R[i + 1][key] - R[i][key]) / dur[i] for i in range(K)]
    n = blocks * 4
    mean = sum(x[:n]) / n
    if mean == 0 or any(v < 0 for v in x):
        continue
    im = (n - 1) / 2
    slope = sum((i - im) * (v - mean) for i, v in enumerate(x[:n])) / sum((i - im) ** 2 for i in range(n))
    y = [v - slope * (i - im) for i, v in enumerate(x[:n])]
    table, dbl = [], []
    for j in range(blocks):
        yy, lab = y[4 * j:4 * j + 4], ARMS[4 * j:4 * j + 4]
        table.append([(sum(yy[p] for p in pick) - sum(yy[p] for p in range(4) if p not in pick)) / 2 / mean * 100 for pick in PICKS])
        dbl.append((sum(v for v, l in zip(yy, lab) if l == "B") - sum(v for v, l in zip(yy, lab) if l == "A")) / 2 / mean * 100)
    d = sum(dbl) / blocks
    null = sorted(sum(c) / blocks for c in itertools.product(*table))
    lo, hi = null[int(0.025 * len(null))], null[int(0.975 * len(null)) - 1]
    arm = {a: sum(v for v, l in zip(x, ARMS) if l == a) / ARMS.count(a) for a in "AB"}
    out[key] = {"per_s": {"A": arm["A"], "B": arm["B"]}, "d_pct": d, "relabel_95_pct": [lo, hi], "outside": bool(d < lo or d > hi),
                "blocks_positive": sum(1 for v in dbl if v > 0)}
print(json.dumps(out, indent=1))
