#!/usr/bin/env python3
"""PLAN-AE-001-S3: a sample's estimate, put through S1's price, against the arm S1 measured.

Offline: the generated data (`plan_ae_001_data.py`) and S1's kept output; no server.

**Fixed before any arm was read:**

- A sample is whole leaves, `ROWS_PER_LEAF` rows each (S1's rows over its walk's
  pages). `random` draws them without replacement, as `plan_ae_001_sample.py`
  does, and is what H4 and H5 are judged by; `spaced` takes every k-th leaf from
  a random start and is read beside it, no hypothesis resting on it.
- The estimate is a value's share of the rows read; the rows matched are that share
  of the relation's present row count, which the engine keeps by itself (PS4).
- **An unseen value names the index**, the arm the engine takes today: a sample
  that saw nothing changes nothing. Read beside it: an unseen value taken as one
  row of the sample (`unseen1`).
- The arm is S1's price's, fitted on `n100k` (`plan_ae_001_s1_report.py`). Without a
  `LIMIT` "the index below 5 % of the rows", S1's flat crossover, is read beside it.
- A cell counts where S1's arms pass its bar: one arm 15 % better at p50 in every
  round. A cell whose exact count is itself priced to the wrong arm is no sample's
  fault: it is listed and left out.
- **A sample holds** at a relation when no counted cell is named wrong in more than
  5 % of the trials; the smallest that held is one above which all others held too.

The states: `own`, S1's relation as it was loaded (H4); `before`, a sample of the
first half of a relation that then doubled, asked at the doubled size (H5), and
`before, old rows`, the same with the row count as old as the sample; `after`, a
new sample of the doubled relation. S1's sizes are the doubled ones, so the arm is
one that was measured, on scattered data over the same distribution. A clustered relation
that doubled holds each value in two runs where S1's held one: its cells without a
`LIMIT` are read, its `LIMIT` cells are not.

    plan_ae_001_s3.py S1.json TOPUP.json --out S3.json [--trials 2000]
"""
import argparse
import json
import operator
import os
import random
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import plan_ae_001_data as data  # noqa: E402
import plan_ae_001_s1_report as s1  # noqa: E402
from plan_ae_001_sample import leaves_of  # noqa: E402

ROWS_PER_LEAF = {"narrow": 111, "wide": 29}
FRACTIONS = (0.001, 0.01, 0.05, 1.0)          # the order's
LEAVES = (1, 2, 5, 10, 20, 50, 100, 200, 400)  # to place the smallest that held
WRONG = 0.05
FLAT = 0.05
RULES = ("price", "unseen1", "flat")


def parse(key):
    m = re.match(r"(\w+)=(\d+)(?:\.\.(\d+))?(?: L(\d+))?$", key)
    return m[1], int(m[2]), int(m[3] or m[2]), int(m[4] or 0)


def priced(coef, matched, limit, n):
    cell = {"matched": matched, "limit": limit}
    cost = {a: sum(x * y for x, y in zip(coef[a], s1.counts(cell, n, a))) for a in coef}
    return "index" if cost["index"] < cost["scan"] else "scan"


def name_arm(rule, coef, seen, read, limit, n):
    """The arm a sample names; `n` is the row count the reader holds."""
    if rule == "flat":
        return "index" if seen / read < FLAT else "scan"
    if seen == 0:
        if rule == "price":
            return "index"
        seen = 1
    return priced(coef, seen / read * n, limit, n)


def draw(total, k, sampler, rng):
    if sampler == "random":
        return rng.sample(range(total), k)
    step = total / k
    start = rng.random() * step
    return [min(total - 1, int(start + i * step)) for i in range(k)]


def rungs(total):
    """`(label, leaves)`: the order's fractions, at least one leaf, then counts of leaves."""
    return ([(f"{f:.1%}", max(1, round(f * total))) for f in FRACTIONS]
            + [(f"{k} leaves", k) for k in LEAVES if k < total])


def per_leaf(columns, cells, rows_per_leaf):
    """Each cell's matching rows on each leaf."""
    leaves = {c: leaves_of(v, rows_per_leaf) for c, v in columns.items()}
    out = {}
    for key in cells:
        col, lo, hi, _ = parse(key)
        out[key] = [sum(leaf[v] for v in range(lo, hi + 1)) for leaf in leaves[col]]
    return out


def read_state(name, state, rel, cells, coef, trials, sampled, held_rows):
    """Every rung's wrong share at every counted cell. `sampled` is the column data the
    sample is of, `held_rows` the row count its reader holds."""
    size, width = len(next(iter(sampled.values()))), ROWS_PER_LEAF[rel["width"]]
    on_leaf = per_leaf(sampled, cells, width)
    total = -(-size // width)
    rows_on = [min(width, size - i * width) for i in range(total)]
    out = []
    for sampler in ("random", "spaced"):
        for label, k in rungs(total):
            rng = random.Random(f"{name}/{state}/{sampler}/{label}")
            runs = 1 if k == total else trials
            wrong = {key: dict.fromkeys(RULES, 0) for key in cells}
            unseen = dict.fromkeys(cells, 0)
            for _ in range(runs):
                idx = draw(total, k, sampler, rng)
                pick = operator.itemgetter(*idx) if k > 1 else (lambda v, i=idx[0]: (v[i],))
                read = sum(pick(rows_on))
                for key, c in cells.items():
                    seen = sum(pick(on_leaf[key]))
                    unseen[key] += seen == 0
                    for rule in RULES:
                        wrong[key][rule] += name_arm(rule, coef, seen, read, c["limit"], held_rows) != c["best"]
            out.append({"sampler": sampler, "rung": label, "leaves": k, "of": total, "rows": k * width if k < total else size,
                        "cells": {key: {"unseen": unseen[key] / runs, **{r: w / runs for r, w in wrong[key].items()}}
                                  for key in cells}})
    return out


def loss(c):
    """What the worse arm costs over the better, pooled p50."""
    p = c["pooled"]
    q = p["index"]["p50"] / p["scan"]["p50"]
    return max(q, 1 / q)


def summary(reads, cells, rule, keep):
    """Per rung: `(rung, cells wrong past 5 %, cells ever wrong, the worst cell, its share)`."""
    out = []
    for x in reads:
        got = {k: v[rule] for k, v in x["cells"].items() if keep(k)}
        worst = max(got, key=got.get)
        out.append((x, sum(w > WRONG for w in got.values()), sum(w > 0 for w in got.values()), worst, got[worst]))
    return out


def smallest(rows):
    """The fewest leaves from which every larger sample held too."""
    best = None
    for x, past, *_ in sorted(rows, key=lambda r: -r[0]["leaves"]):
        if past:
            break
        best = x
    return f"{best['leaves']} of {best['of']} leaves, {best['rows']:,} rows" if best else "none"


def report(result):
    print("\n## The cells\n\n| relation | read by S1 | pass the bar | by the walk | exact count priced wrong "
          "| flat 5 % wrong on the exact count, no LIMIT |\n|" + "---|" * 6)
    for name, r in result["relations"].items():
        print(f"| `{name}` | {r['read']} cells | {len(r['cells']) + len(r['left_out'])} cells "
              f"| {sum(c['best'] == 'scan' for c in list(r['cells'].values()) + list(r['left_out'].values()))} cells | "
              + (", ".join(f"`{k}` ({c['loss']:.1f}x, {c['best']})" for k, c in r["left_out"].items()) or "none")
              + " | " + (", ".join(f"`{k}`" for k in r["flat_wrong"]) or "none") + " |")
    kinds = (("no LIMIT", lambda k: " L" not in k), ("LIMIT 10", lambda k: " L" in k))
    print("\n## The smallest sample that held\n\n| relation | state | shape | cells | rule | random | spaced |\n|" + "---|" * 7)
    for name, r in result["relations"].items():
        for state, reads in r["states"].items():
            for what, keep in kinds:
                mine = [k for k in reads[0]["cells"] if keep(k)]
                if not mine:
                    continue
                for rule in RULES:
                    if rule == "flat" and what != "no LIMIT":
                        continue
                    # a cell the flat rule misses on the exact count is not the sample's, as with the price
                    ok = (lambda k, keep=keep, r=r: keep(k) and k not in r["flat_wrong"]) if rule == "flat" else keep
                    held = [smallest(summary([x for x in reads if x["sampler"] == s], r["cells"], rule, ok))
                            for s in ("random", "spaced")]
                    print(f"| `{name}` | {state} | {what} | {len(mine)} | {rule} | {held[0]} | {held[1]} |")
    print("\n## Every rung, by the price\n\n| relation | state | shape | sampler | sample | rows read "
          "| wrong past 5 % | ever wrong | worst cell | wrong there | unseen there | the wrong arm costs |\n|" + "---|" * 12)
    for name, r in result["relations"].items():
        for state, reads in r["states"].items():
            for what, keep in kinds:
                if not any(keep(k) for k in reads[0]["cells"]):
                    continue
                for x, past, ever, worst, w in summary(reads, r["cells"], "price", keep):
                    print(f"| `{name}` | {state} | {what} | {x['sampler']} | {x['rung']} ({x['leaves']} of {x['of']}) "
                          f"| {x['rows']:,} | {past} | {ever} | " + (f"`{worst}` | {w:.1%} | {x['cells'][worst]['unseen']:.1%} "
                          f"| {r['cells'][worst]['loss']:.2f}x |" if w else "- | 0 | - | - |"))
    print("\n## Every cell wrong in more than 5 % of trials, by the price, `own`, random, the order's fractions\n")
    for name, r in result["relations"].items():
        for x in r["states"]["own"]:
            if x["sampler"] == "random" and x["rung"].endswith("%"):
                bad = {k: v for k, v in x["cells"].items() if v["price"] > WRONG}
                print(f"{name} {x['rung']} ({x['leaves']} leaves):", "; ".join(
                    f"{k} {v['price']:.0%} (unseen {v['unseen']:.0%}, best {r['cells'][k]['best']}, "
                    f"{r['cells'][k]['loss']:.1f}x)" for k, v in bad.items()) or "none")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("s1", nargs="+")
    ap.add_argument("--out", required=True)
    ap.add_argument("--trials", type=int, default=2000)
    a = ap.parse_args()
    relations = {}
    for path in a.s1:
        with open(path) as f:
            relations.update(json.load(f)["relations"])
    base = relations["n100k"]
    coef = {arm: s1.fit(base["cells"], base["rows"], arm) for arm in ("index", "scan")}
    result = {"trials": a.trials, "price": coef, "relations": {}}
    made = {}
    for name, rel in relations.items():
        n = rel["rows"]
        counted = {k: {"best": s1.verdict(c), "loss": loss(c), "matched": c["matched"], "limit": c["limit"]}
                   for k, c in rel["cells"].items() if s1.verdict(c) != "-"}
        left_out = {k: c for k, c in counted.items() if priced(coef, c["matched"], c["limit"], n) != c["best"]}
        cells = {k: c for k, c in counted.items() if k not in left_out}
        for doubled in (False, True):
            at = (n, rel["layout"], doubled)
            if at not in made:
                made[at] = {c: data.column_values(c, n // 2 if doubled else n, rel["layout"], 7, doubled) for c in data.COLUMNS}
        own, grown = made[n, rel["layout"], False], made[n, rel["layout"], True]
        half = {c: v[:n // 2] for c, v in grown.items()}
        still = cells if rel["layout"] == "scattered" else {k: c for k, c in cells.items() if not c["limit"]}
        r = result["relations"][name] = {
            "rows": n, "read": len(rel["cells"]), "cells": cells, "left_out": left_out,
            "flat_wrong": [k for k, c in counted.items() if not c["limit"]
                           and ("index" if c["matched"] / n < FLAT else "scan") != c["best"]],
            "states": {"own": read_state(name, "own", rel, cells, coef, a.trials, own, n),
                       "before": read_state(name, "before", rel, still, coef, a.trials, half, n),
                       "before, old rows": read_state(name, "before", rel, still, coef, a.trials, half, n // 2),
                       "after": read_state(name, "after", rel, still, coef, a.trials, grown, n)}}
        for state, reads in r["states"].items():
            if state != "before, old rows":
                for x in reads:
                    if x["leaves"] == x["of"]:
                        assert not any(v["price"] for v in x["cells"].values()), (name, state, x)
    with open(a.out, "w") as f:
        json.dump(result, f, indent=1)
    report(result)


if __name__ == "__main__":
    main()
