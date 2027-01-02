#!/usr/bin/env python3
"""The tables of results-io-af-001-s2, from slices.jsonl beside it.

A cell is the median of the rounds; a ratio is taken inside a round and printed as
its lowest and highest."""
import collections
import json
import os

rows = [json.loads(x) for x in open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "slices.jsonl"))]
at = collections.defaultdict(dict)
for r in rows:
    at[r["part"], r["cell"], r["mode"], r["shape"], r["arm"]][r["round"]] = r
med = lambda xs: sorted(xs)[len(xs) // 2]  # noqa: E731
shapes = "b:s8 b:s64 b:s512 h:s64 b:c8 b:c64 h:c64 b:c512".split()


def get(key, f):
    return {n: f(r) for n, r in at.get(key, {}).items()}


def ratio(a, b):
    xs = [a[n] / b[n] for n in a if n in b]
    return f"{min(xs):.2f}-{max(xs):.2f}"


print("errors", sum(r["errors"] for r in rows), "wrong", sum(r["wrong"] for r in rows), "slices", len(rows))
arms = ["off"] + [f"{h}{w}" for h in "ktr" for w in ("4", "8", "8y", "16", "32")]
for q in ("p50_us", "p99_us"):
    print(f"\nsweep, cold, closed: statement {q}")
    print("shape  " + " ".join(f"{a:>6}" for a in arms))
    for s in shapes:
        print(f"{s:<7}" + " ".join(
            f"{med(get(('sweep', 'cold', 'closed', s, a), lambda r: r['stmt'][q]).values()):>6.0f}" for a in arms))
print("\nsweep: off / arm at p50, lowest-highest of the rounds; and pages asked a statement (k)")
for s in shapes:
    off = get(("sweep", "cold", "closed", s, "off"), lambda r: r["stmt"]["p50_us"])
    print(f"{s:<7}" + " ".join(
        f"{a}:{ratio(off, get(('sweep', 'cold', 'closed', s, a), lambda r: r['stmt']['p50_us']))}"
        for a in ("k4", "k8", "k16", "k32", "t8", "r8", "r16")) + "  asked " + " ".join(
        f"{med(get(('sweep', 'cold', 'closed', s, a), lambda r: r['asked'] / r['statements']).values()):.1f}"
        for a in ("k4", "k8", "k16", "k32")))
for mode in ("hot", "park"):
    for q in ("p50_us", "p99_us"):
        print(f"\nbeside: the {mode} sessions' {q}, and off / arm lowest-highest")
        for s in "b:s8 b:s64 b:s512 h:s64 b:c64".split():
            key = lambda a: ("beside", "cold", mode, s, a)  # noqa: E731
            f = lambda r: r["beside"][q]  # noqa: E731
            print(f"{s:<7}" + " ".join(
                f"{a}={med(get(key(a), f).values()):.0f}" + ("" if a.startswith("off") else
                    f"({ratio(get(key('offr' if a[0] == 'r' else 'off'), f), get(key(a), f))})")
                for a in ("off", "offr", "k8", "k8y", "t8", "t8y", "r8", "r8y")))
for cell in ("pool", "warm"):
    print(f"\nheld, {cell}: p50, p99 of o / off / k8; per_s off/o and k8/o, lowest-highest")
    for s in shapes:
        key = lambda a: ("held", cell, "closed", s, a)  # noqa: E731
        line = " ".join(f"{a}={med(get(key(a), lambda r: r['stmt']['p50_us']).values()):.1f},"
                        f"{med(get(key(a), lambda r: r['stmt']['p99_us']).values()):.1f}" for a in ("o", "off", "k8"))
        t = {a: get(key(a), lambda r: r["per_s"]) for a in ("o", "off", "k8")}
        print(f"{s:<7}{line}  off/o {ratio(t['off'], t['o'])}  k8/o {ratio(t['k8'], t['o'])}  "
              f"k8/off {ratio(t['k8'], t['off'])}  asked {sum(get(key('k8'), lambda r: r['asked']).values())}")
print("\nash, the last round, sweep: samples by event")
for a in ("off", "k8", "k16"):
    c = collections.Counter()
    for s in shapes:
        c.update(at["sweep", "cold", "closed", s, a].get(3, {}).get("ash", {}))
    print(a, dict(c.most_common(6)))
print("\nthe hot sessions' backlog: p99 from the due instant, and from the send (own)")
for s in "b:s8 b:s64 b:s512 h:s64 b:c64".split():
    print(f"{s:<7}" + " ".join(
        f"{a}={med(get(('beside', 'cold', 'hot', s, a), lambda r: r['beside']['p99_us']).values()):.0f}/"
        f"{med(get(('beside', 'cold', 'hot', s, a), lambda r: r['beside_own']['p99_us']).values()):.0f}"
        for a in ("off", "k8", "k8y")))
print("\nH5: a width's figure over the best width's, the kernel's hand-on, median of the rounds, lowest-highest")
for q in ("p50_us", "p99_us"):
    for s in shapes:
        c = {a: get(("sweep", "cold", "closed", s, a), lambda r: r["stmt"][q]) for a in ("k4", "k8", "k16", "k32")}
        best = {n: min(c[a][n] for a in c) for n in c["k4"]}
        print(f"{q[:3]} {s:<7}" + " ".join(
            f"{a}={med([c[a][n] / best[n] for n in best]):.2f}({ratio(c[a], best)})" for a in c))
print("\nQ6: k8 / k8y, lowest-highest: statement p50 beside hot sessions; hot p99; park p99")
for s in "b:s8 b:s64 b:s512 h:s64 b:c64".split():
    g = lambda m, a, f: get(("beside", "cold", m, s, a), f)  # noqa: E731
    print(f"{s:<7}" + " ".join(ratio(g(m, "k8", f), g(m, "k8y", f)) for m, f in (
        ("hot", lambda r: r["stmt"]["p50_us"]), ("hot", lambda r: r["beside"]["p99_us"]),
        ("park", lambda r: r["beside"]["p99_us"]))))
