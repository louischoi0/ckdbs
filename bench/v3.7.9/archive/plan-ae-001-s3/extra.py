"""PLAN-AE-001-S3, read after the arms: what a sample is worth against today's arm, an exact
check of the simulation, and the misses that are the price's rather than the sample's.

    extra.py S3.json     (from the repository root)
"""
import json, math, os, sys
sys.path.insert(0, "tools")
import plan_ae_001_s3 as s3
d = json.load(open(sys.argv[1]))
coef, rel = d["price"], d["relations"]

def tail(n, m, r, cut):
    """P(a sample of r of n rows, m of them matching, shows at least `cut` matches)."""
    lc = lambda a, b: math.lgamma(a + 1) - math.lgamma(b + 1) - math.lgamma(a - b + 1)
    return sum(math.exp(lc(m, k) + lc(n - m, r - k) - lc(n, r)) for k in range(cut, min(m, r) + 1) if r - k <= n - m)

print("## Worth: a counted cell's expected p50 over its best arm's; today is the index everywhere")
print("relation state sampler rung | cells | today mean, worst | sample mean, worst | index-best cells: worst expected | cells it leaves over 1.15 expected, today / sample")
for name, r in rel.items():
    for state in ("own", "before"):
        for x in r["states"][state]:
            if not x["rung"].endswith("%"): continue
            c = {k: r["cells"][k] for k in x["cells"]}
            today = {k: v["loss"] if v["best"] == "scan" else 1.0 for k, v in c.items()}
            mine = {k: 1 + x["cells"][k]["price"] * (v["loss"] - 1) for k, v in c.items()}
            hurt = max(((mine[k], k) for k, v in c.items() if v["best"] == "index"), default=(1, "-"))
            w = max(mine, key=mine.get); t = max(today, key=today.get)
            gm = lambda q: math.exp(sum(map(math.log, q.values())) / len(q))
            print(f"{name} {state} {x['sampler']} {x['rung']} ({x['leaves']}) | {len(c)} | {gm(today):.2f}, {today[t]:.1f} {t} | {gm(mine):.3f}, {mine[w]:.2f} {w} | {hurt[0]:.2f} {hurt[1]} | {sum(v > 1.15 for v in today.values())} / {sum(v > 1.15 for v in mine.values())}")

print("\n## Exact old counts: arms named wrong by the whole first half")
for name, r in rel.items():
    for state in ("before", "before, old rows"):
        x = next(x for x in r["states"][state] if x["leaves"] == x["of"])
        print(name, state, [(k, r["cells"][k]["loss"]) for k, v in x["cells"].items() if v["price"]])

print("\n## The simulation against the exact hypergeometric tail (scattered, own, random)")
gap = []
for name, r in rel.items():
    if name == "clustered": continue
    n = r["rows"]
    for x in r["states"]["own"]:
        if x["sampler"] != "random" or x["leaves"] == x["of"]: continue
        for k, v in x["cells"].items():
            c, R = r["cells"][k], x["rows"]
            cut = next((s for s in range(1, R + 1) if s3.name_arm("price", coef, s, R, c["limit"], n) == "scan"), R + 1)
            p = tail(n, c["matched"], R, cut)
            p = p if c["best"] == "index" else 1 - p
            gap.append((abs(p - v["price"]), name, x["rung"], k, round(p, 4), v["price"]))
gap.sort(reverse=True)
print(len(gap), "cells x rungs; widest gaps", gap[:5], "median", gap[len(gap) // 2][0])

print("\n## No LIMIT, index-best cells under the relation's own measured crossover instead of the price's")
CROSS = {"n10k": .061, "n10k-top": .061, "n100k": .043, "n100k-top": .043, "heap": .077, "heap-top": .077, "wide": .060}
for name, at in CROSS.items():
    r = rel[name]; n = r["rows"]; W = s3.ROWS_PER_LEAF["wide" if name == "wide" else "narrow"]; L = -(-n // W)
    for k in sorted({max(1, round(f * L)) for f in (.01, .05)} | {10, 20, 50, 100, 200}):
        if k >= L: continue
        R = k * W; out = {}
        for key, c in r["cells"].items():
            if c["limit"]: continue
            p = tail(n, c["matched"], R, math.ceil(at * R))
            out[key] = p if c["best"] == "index" else 1 - p
        w = max(out, key=out.get)
        print(f"{name} at {at:.1%}: {k} of {L} leaves, {R} rows: past 5 % {sum(v > .05 for v in out.values())}, worst {w} {out[w]:.1%} ({r['cells'][w]['loss']:.2f}x)")
print("\nthe price's own crossing, no LIMIT / LIMIT 10:")
for n in (10_000, 100_000, 1_000_000):
    print(n, [f"{next(m for m in range(1, n) if s3.priced(coef, m, lim, n) == 'scan') / n:.3%}" for lim in (0, 10)])
print("wrong at 1 leaf .. for clustered, own:")
for x in rel["clustered"]["states"]["own"]:
    print(x["sampler"], x["rung"], x["leaves"], {k: round(v["price"], 3) for k, v in x["cells"].items() if v["price"] > .05})
