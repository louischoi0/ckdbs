#!/usr/bin/env python3
"""The tables of results-io-af-001-s3, from slices.jsonl beside it (the sweep) and in
landed/. A cell is the median of the rounds; a ratio is taken inside a round and printed
as its lowest and highest. `*` marks a held figure worse in all three rounds than the
opening's worst."""
import collections
import json
import os

here = os.path.dirname(os.path.abspath(__file__))
med = lambda xs: sorted(xs)[len(xs) // 2]  # noqa: E731
COLD = [("b:in8", "closed"), ("b:in64", "closed"), ("b:in8", "hot"), ("b:in64", "hot"), ("b:up64", "hot")]
HELD = [("b:s64", "closed"), ("b:in8", "closed"), ("b:in64", "closed"), ("b:up64", "hot")]
STMT = {q: (lambda r, q=q: r["stmt"][q + "_us"]) for q in ("p50", "p99")}
MORE = {"beside p50": lambda r: r["beside"]["p50_us"], "beside p99": lambda r: r["beside"]["p99_us"],
        "beside own p99": lambda r: r["beside_own"]["p99_us"]}


def load(d):
    rows = [json.loads(x) for x in open(os.path.join(here, d, "slices.jsonl"))]
    at = collections.defaultdict(dict)
    for r in rows:
        at[r["part"], r["cell"], r["mode"], r["shape"], r["arm"]][r["round"]] = r
    print(f"\n==== {d or 'sweep'}: slices {len(rows)} errors {sum(r['errors'] for r in rows)} "
          f"wrong {sum(r['wrong'] for r in rows)} unsent {sum(r['unsent'] for r in rows)}")
    run = json.load(open(os.path.join(here, d, "run.json")))
    print("device p50", [p["p50_us"] for p in run["probes"]], "wall_s", run["wall_s"],
          "load", run["host_before"]["loadavg"], "|", run["host_after"]["loadavg"])
    return at


def line(at, part, cell, mode, shape, arms, name, f):
    got = {a: {n: f(r) for n, r in at[part, cell, mode, shape, a].items()} for a in arms}
    base = got[arms[0]]
    return f"{shape:<7}{mode:<7}{name:<15}" + " ".join(
        f"{a}={med(got[a].values()):.1f}" + ("" if a == arms[0] else
            f"({min(base[n] / got[a][n] for n in base):.2f}-{max(base[n] / got[a][n] for n in base):.2f})")
        for a in arms)


for d, arms in (("", ["off", "w8", "w32", "w8g", "w32g"]), ("landed", ["off", "w8", "w32"])):
    at = load(d)
    print("cold: us, and off / arm, lowest-highest of the rounds")
    for shape, mode in COLD:
        for name, f in (STMT | (MORE if mode == "hot" else {})).items():
            print(line(at, "keys", "cold", mode, shape, arms, name, f))
        print(f"{shape:<7}{mode:<7}a statement: " + "  ".join(
            f"{a} asked {med([r['asked'] / r['statements'] for r in at['keys', 'cold', mode, shape, a].values()]):.1f}"
            f" parks {med([r['parks'] / r['statements'] for r in at['keys', 'cold', mode, shape, a].values()]):.1f}"
            for a in arms) + "  n " + str([r["statements"] for r in at["keys", "cold", mode, shape, "off"].values()]))
    if d:
        print("\nheld: o / off / w32; per_s as arm / o")
        for cell in ("pool", "warm"):
            worse = collections.Counter()
            for shape, mode in HELD:
                for name, f in ({"per_s": lambda r: r["per_s"]} | STMT | (MORE if mode == "hot" else {})).items():
                    if mode == "hot" and name == "per_s":
                        continue  # paced: it says nothing
                    got = {a: [f(r) for _n, r in sorted(at["keys-held", cell, mode, shape, a].items())]
                           for a in ("o", "off", "w32")}
                    bad = {a: (max(got[a]) < min(got["o"])) if name == "per_s" else (min(got[a]) > max(got["o"]))
                           for a in ("off", "w32")}
                    worse.update(a for a in bad if bad[a])
                    print(f"{cell:<5}{shape:<7}{name:<15}" + "  ".join(
                        f"{a}{'*' if bad.get(a) else ''}={med(got[a]):.1f} [{min(got[a]):.1f}-{max(got[a]):.1f}]" for a in got))
                print(f"{cell:<5}{shape:<7}asked " + str({a: sum(r["asked"] for r in
                      at["keys-held", cell, mode, shape, a].values()) for a in ("off", "w32")}))
            print(cell, "worse in every round:", dict(worse))
    print("\nwaits of the last round, us")
    for shape, mode in COLD:
        for a in arms[:3]:
            r = at["keys", "cold", mode, shape, a][3]
            print(f"{shape:<7}{mode:<7}{a:<4}n={r['statements']:<6}" +
                  " ".join(f"{k}={v['total_us']}" for k, v in r["waits"].items()) + f"  ash {r['ash']}")
print("\n==== the resident UPDATE alone: median [lowest-highest], and statements that held the core 50 ms or more")
both = collections.defaultdict(list)
mid = lambda xs: (sorted(xs)[(len(xs) - 1) // 2] + sorted(xs)[len(xs) // 2]) / 2  # noqa: E731
for d in ("write-held", "write-held-2"):
    at = load(d)
    for a in ("o", "off", "w32"):
        both[a] += (rows := [r for _n, r in sorted(at["write-held", "pool", "hot", "b:up64", a].items())])
        print(f"{d:<13}{a:<4}" + "  ".join(
            f"{q} {mid([STMT[q](r) for r in rows]):.0f} [{min(STMT[q](r) for r in rows):.0f}-{max(STMT[q](r) for r in rows):.0f}]"
            for q in STMT))
for a, rows in both.items():
    print(f"both, {len(rows)} rounds, {a:<4}" + "  ".join(f"{q} {mid([STMT[q](r) for r in rows]):.0f}" for q in STMT) +
          f"  beside p99 {mid([r['beside']['p99_us'] for r in rows]):.0f}"
          f"  stalls {sorted(round(r['stmt']['max_us'] / 1000) for r in rows if r['stmt']['max_us'] >= 50000)} ms")
