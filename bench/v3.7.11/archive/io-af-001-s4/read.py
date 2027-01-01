#!/usr/bin/env python3
"""The tables of results-io-af-001-s4, from sweep/, warm/ and pool/ beside it, by rule.md's rules.
A cell is the median of the rounds; a ratio is taken inside a round."""
import collections
import json
import os
import statistics

here = os.path.dirname(os.path.abspath(__file__))
med = statistics.median
W = ["w4", "w8", "w16", "w32"]
FIG = {"p50": lambda r: r["stmt"]["p50_us"], "p99": lambda r: r["stmt"]["p99_us"]}
BESIDE = {"beside p99": lambda r: r["beside"]["p99_us"], "beside own p99": lambda r: r["beside_own"]["p99_us"],
          "beside p50": lambda r: r["beside"]["p50_us"]}


def load(d):
    at = collections.defaultdict(dict)
    rows = [json.loads(x) for x in open(os.path.join(here, d, "slices.jsonl"))]
    for r in rows:
        at[r["part"], r["cell"], r["shape"], r["arm"]][r["round"]] = r
    run = json.load(open(os.path.join(here, d, "run.json")))
    print(f"\n==== {d}: slices {len(rows)} errors {sum(r['errors'] for r in rows)} wrong {sum(r['wrong'] for r in rows)} "
          f"unsent {sum(r['unsent'] for r in rows)}; device p50 {[p['p50_us'] for p in run['probes']]} wall {run['wall_s']} s "
          f"load {run['host_before']['loadavg']} | {run['host_after']['loadavg']}")
    stalls = collections.defaultdict(list)
    for r in rows:
        if r["stmt"].get("max_us", 0) >= 50000:
            stalls[r["arm"]].append((r["shape"], r["cell"], round(r["stmt"]["max_us"] / 1000)))
    print("statements that held 50 ms or more:", dict(stalls), "of slices an arm", collections.Counter(r["arm"] for r in rows))
    return at


at = load("sweep")
shapes = list(dict.fromkeys(k[2] for k in at if k[0] == "close"))
beats = collections.defaultdict(list)
for s in sorted(shapes):
    n = [r["statements"] for r in at["close", "cold", s, "off"].values()]
    print(f"\n{s}  n {n}  asked a statement " + " ".join(
        f"{a} {med([r['asked'] / r['statements'] for r in at['close', 'cold', s, a].values()]):.0f}" for a in W)
        + "  parks " + " ".join(f"{a} {med([r['parks'] / r['statements'] for r in at['close', 'cold', s, a].values()]):.1f}" for a in ["off"] + W))
    for name, f in (FIG | BESIDE).items():
        g = {a: {k: f(r) for k, r in at["close", "cold", s, a].items()} for a in ["off"] + W}
        print(f"  {name:<15}off={med(g['off'].values()):.0f} " + " ".join(
            f"{a}={med(g[a].values()):.0f}({min(g['off'][k] / g[a][k] for k in g[a]):.2f}-{max(g['off'][k] / g[a][k] for k in g[a]):.2f})" for a in W))
        for a in W:
            for b in W:
                q = [g[a][k] / g[b][k] for k in g[a]]
                if a != b and med(q) >= 1.15 and min(q) > 1:
                    beats[a].append((s, name, b, round(med(q), 2), round(min(q), 2), "decides" if name != "p99" or min(n) >= 100 else "states"))
print("\nH5: a width, and where another beats it by 15 % or more in the median and in every round")
for a in W:
    print(a)
    for x in beats[a]:
        print("   ", *x)
print("\nH6: parked sessions' p99, off and w32 by round")
for s in sorted({k[2] for k in at if k[0] == "close-park"}):
    o, w = ([r["beside"]["p99_us"] for _n, r in sorted(at["close-park", "cold", s, a].items())] for a in ("off", "w32"))
    o5, w5 = ([r["beside"]["p50_us"] for _n, r in sorted(at["close-park", "cold", s, a].items())] for a in ("off", "w32"))
    print(f"  {s:<7}off {[round(x) for x in o]} w32 {[round(x) for x in w]} {'REFUTED' if min(w) > max(o) else 'holds'}  p50 {med(o5):.0f} {med(w5):.0f}")
for d in ("warm", "pool"):
    if not os.path.exists(os.path.join(here, d, "run.json")):
        continue
    at = load(d)
    worse = collections.Counter()
    for s in dict.fromkeys(k[2] for k in at):
        for name, f in ({"per_s": lambda r: 1e6 / r["per_s"]} | FIG).items():
            g = {a: {k: f(r) for k, r in at["close-held", d, s, a].items()} for a in ("o", "off", "w32")}
            out = []
            for a, b in (("off", "o"), ("w32", "o"), ("w32", "off")):
                q = [g[a][k] / g[b][k] for k in g[a]]
                up = sum(x > 1 for x in q)
                bad = med(q) > 1 and up >= len(q) - (len(q) >= 8)
                good = med(q) < 1 and up <= (len(q) >= 8)
                worse[a + "/" + b, "worse" if bad else "better" if good else "-"] += 1
                out.append(f"{a}/{b} {100 * (med(q) - 1):+.1f}% {up}/{len(q)}{'*' if bad else '+' if good else ''}")
            print(f"  {s:<6} {name:<6} o={med(g['o'].values()):.1f}  " + "  ".join(out))
        print(f"  {s:<6} asked {sum(r['asked'] for a in ('off', 'w32') for r in at['close-held', d, s, a].values())}")
    print(d, dict(worse))
if os.path.exists(os.path.join(here, "pool2", "run.json")):
    at = load("pool2")
    for s in dict.fromkeys(k[2] for k in at):
        for name, f in ({"per_s": lambda r: 1e6 / r["per_s"]} | FIG).items():
            g = {a: {k: f(r) for k, r in at["close-held", "pool", s, a].items()} for a in ("o", "off", "w32")}
            out = []
            for a, b in (("off", "o"), ("w32", "o"), ("w32", "off")):
                q = [g[a][k] / g[b][k] for k in g[a]]
                up = sum(x > 1 for x in q)
                out.append(f"{a}/{b} {100 * (med(q) - 1):+.1f}% {up}/{len(q)}" + ("*" if med(q) > 1 and up >= 10 else "+" if med(q) < 1 and up <= 2 else ""))
            print(f"  {s:<6} {name:<6} o={med(g['o'].values()):.1f}  " + "  ".join(out))
