#!/usr/bin/env python3
"""sweep2 (the changed engine, cold, off against 16 pages, three rounds), stall (the resident UPDATE, fourteen
rounds) and the sweep's waits in its last round. A cell is the median of the rounds, a ratio is taken inside one."""
import collections
import json
import os
import statistics

here = os.path.dirname(os.path.abspath(__file__))
med = statistics.median


def load(d):
    rows = [json.loads(x) for x in open(os.path.join(here, d, "slices.jsonl"))]
    run = json.load(open(os.path.join(here, d, "run.json")))
    print(f"\n==== {d}: slices {len(rows)} errors {sum(r['errors'] for r in rows)} wrong {sum(r['wrong'] for r in rows)} "
          f"device p50 {[p['p50_us'] for p in run['probes']]} wall {run['wall_s']} s load {run['host_before']['loadavg']} | {run['host_after']['loadavg']}")
    return rows


rows = load("sweep2")
at = {(r["shape"], r["arm"], r["round"]): r for r in rows}
F = {"p50": lambda r: r["stmt"]["p50_us"], "p99": lambda r: r["stmt"]["p99_us"],
     "beside p99": lambda r: r["beside"]["p99_us"], "own p99": lambda r: r["beside_own"]["p99_us"]}
for s in sorted({r["shape"] for r in rows}):
    for k, f in F.items():
        o, w = ([f(at[s, a, n]) for n in (1, 2, 3)] for a in ("off", "w16"))
        q = [a / b for a, b in zip(o, w)]
        print(f"  {s:<7}{k:<11} off {med(o):>7.0f} {[round(x) for x in o]}  w16 {med(w):>7.0f} {[round(x) for x in w]}  off/w16 {min(q):.2f} to {max(q):.2f}")
rows = load("stall")
for a in ("o", "off", "w16"):
    m = [r for r in rows if r["arm"] == a]
    held = [round(r["stmt"]["max_us"] / 1000) for r in m if r["stmt"]["max_us"] >= 50000]
    print(f"  {a:<4} slices {len(m)} p50 {med(r['stmt']['p50_us'] for r in m):.0f} p99 {med(r['stmt']['p99_us'] for r in m):.0f} "
          f"beside p99 {med(r['beside']['p99_us'] for r in m):.0f} held 50 ms: {len(held)} {sorted(held)} asked {sum(r['asked'] for r in m)}"
          f" MiB written a slice {min(r['write_bytes'] for r in m) >> 20} to {max(r['write_bytes'] for r in m) >> 20}")
rows = [json.loads(x) for x in open(os.path.join(here, "sweep", "slices.jsonl"))]
last = max(r["round"] for r in rows)
print("\n==== waits, sweep, the last round, ms a slice")
for s in ("b:s64", "b:in64", "b:up64", "h:s64"):
    for a in ("off", "w16", "w32"):
        r = next(r for r in rows if r["part"] == "close" and r["shape"] == s and r["arm"] == a and r["round"] == last)
        w = collections.Counter({k: v["total_us"] / 1000 for k, v in r["waits"].items()})
        print(f"  {s:<7}{a:<4} n {r['statements']} " + "  ".join(f"{k} {v:.0f}" for k, v in w.most_common(3)) + f"  ash {r.get('ash')}")
