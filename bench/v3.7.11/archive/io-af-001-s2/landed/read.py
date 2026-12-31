#!/usr/bin/env python3
"""The landed build's tables: medians of three rounds, ratios inside a round, lowest-highest."""
import collections
import json
import os

rows = [json.loads(x) for x in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "slices.jsonl"))]
at = collections.defaultdict(dict)
for r in rows:
    at[r["part"], r["cell"], r["shape"], r["arm"]][r["round"]] = r


def med(xs):
    return sorted(xs)[len(xs) // 2]


def cell(key, f):
    return {n: f(r) for n, r in at[key].items()}


def ratio(a, b):
    xs = [a[n] / b[n] for n in a]
    return f"{min(xs):.2f}-{max(xs):.2f}"


print("errors", sum(r["errors"] for r in rows), "wrong", sum(r["wrong"] for r in rows), "slices", len(rows))
VIEWS = (("statement p50", lambda r: r["stmt"]["p50_us"]), ("statement p99", lambda r: r["stmt"]["p99_us"]),
         ("hot p50 from due", lambda r: r["beside"]["p50_us"]), ("hot p99 from due", lambda r: r["beside"]["p99_us"]),
         ("hot p99 from send", lambda r: r["beside_own"]["p99_us"]))
for name, f in VIEWS:
    print(f"\ncold, paced, two hot sessions beside: {name}, us; off / arm")
    for s in "b:s8 b:s64 b:s512 h:s64 b:c64".split():
        c = {a: cell(("landed", "cold", s, a), f) for a in ("off", "w8", "w32")}
        print(f"{s:<7}" + " ".join(f"{a}={med(c[a].values()):.0f}" + ("" if a == "off" else f"({ratio(c['off'], c[a])})")
                                   for a in c))
for where in ("pool", "warm"):
    for name, f in (("per_s", lambda r: r["per_s"]), ("p50", lambda r: r["stmt"]["p50_us"]), ("p99", lambda r: r["stmt"]["p99_us"])):
        print(f"\n{where}, closed: {name}, o / off / w32; off/o, w32/o, w32/off")
        for s in "b:s8 b:s64 b:s512 h:s64 b:c8 b:c64 h:c64 b:c512".split():
            c = {a: cell(("landed-held", where, s, a), f) for a in ("o", "off", "w32")}
            print(f"{s:<7}" + " ".join(f"{med(c[a].values()):.1f}" for a in c) +
                  f"  {ratio(c['off'], c['o'])}  {ratio(c['w32'], c['o'])}  {ratio(c['w32'], c['off'])}")
    print("asked", sum(r["asked"] for r in rows if r["part"] == "landed-held" and r["cell"] == where))
print("\nround 3 waits, cold paced: io.page_read ms, sched.run_queue ms, statements; ASH samples")
for s in "b:s64 b:c64".split():
    for a in ("off", "w8", "w32"):
        r = at["landed", "cold", s, a][3]
        w = {k: r["waits"].get(k, {}).get("total_us", 0) / 1000 for k in ("io.page_read", "sched.run_queue")}
        print(s, a, {k: round(v, 1) for k, v in w.items()}, r["statements"], r.get("ash"))
print("\nH4: figures worse than the worst of the opening's three rounds in all three rounds (arm, shape, figure, times the opening's median)")
FIGS = (("per_s", lambda r: r["per_s"]), ("p50", lambda r: r["stmt"]["p50_us"]), ("p99", lambda r: r["stmt"]["p99_us"]))
for where in ("pool", "warm"):
    n = 0
    for arm in ("off", "w32"):
        for s in "b:s8 b:s64 b:s512 h:s64 b:c8 b:c64 h:c64 b:c512".split():
            for name, f in FIGS:
                o, x = (sorted(cell(("landed-held", where, s, a), f).values()) for a in ("o", arm))
                n += 1
                if (x[-1] < o[0]) if name == "per_s" else (x[0] > o[-1]):
                    print(f"{where} {arm} {s} {name} {x[1] / o[1]:.3f}")
    print(f"{where}: {n} read")
