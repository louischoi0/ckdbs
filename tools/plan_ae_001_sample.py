#!/usr/bin/env python3
"""PLAN-AE-001: what a sample of a relation's leaves says of each value's share.

R2 and R3 of `workorder-plan-ae-001-what-a-skewed-column-costs.md`: computed
outside the server over the generated data (`plan_ae_001_data.py`), standing
in for a gather that was not run in the engine. A leaf is `--rows-per-leaf`
consecutive rows in tuple key order, the figure read off the loaded relation
(rows / pages of its walk, `plan_ae_001_arms.py`); a sample is that many whole
leaves without replacement, at least one, every row of a leaf read.

    plan_ae_001_sample.py --rows 100000 --rows-per-leaf 110 [--trials 200]
                          [--fractions 0.001,0.01,0.05,1] [--out F.json]

For each column, layout and fraction it prints, over the trials, each chosen
value's true share against the estimate's p5, p50 and p95 and the share of
trials that never saw the value. An unseen value's estimate is 0: what a
reader does with it is S3's question, so `rows` (the rows read) is kept beside
the estimate to bound it.
"""
import argparse
import collections
import json
import random

import plan_ae_001_data as data


def leaves_of(values, rows_per_leaf):
    """Each leaf's value counts, in tuple key order."""
    return [collections.Counter(values[i:i + rows_per_leaf])
            for i in range(0, len(values), rows_per_leaf)]


def sample(leaves, fraction, rng):
    """`(rows read, value -> rows seen)` of one sample."""
    k = max(1, round(fraction * len(leaves)))
    seen = collections.Counter()
    for leaf in rng.sample(leaves, k):
        seen.update(leaf)
    return sum(seen.values()), seen


def percentile(ordered, q):
    return ordered[min(len(ordered) - 1, int(q * len(ordered)))]


def shown_values(column):
    """Every value of a short column; a few ranks of a long one."""
    n = len(data.SHARES[column])
    return range(1, n + 1) if n <= 9 else [v for v in (1, 2, 5, 10, 100, 1000) if v <= n]


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--rows", type=int, required=True)
    ap.add_argument("--rows-per-leaf", type=int, required=True)
    ap.add_argument("--fractions", default="0.001,0.01,0.05,1")
    ap.add_argument("--trials", type=int, default=200)
    ap.add_argument("--seed", type=int, default=7)
    ap.add_argument("--out")
    a = ap.parse_args()
    out = []
    for layout in data.LAYOUTS:
        for column in data.COLUMNS:
            leaves = leaves_of(data.column_values(column, a.rows, layout, a.seed), a.rows_per_leaf)
            truth = data.value_counts(column, a.rows)
            for fraction in (float(x) for x in a.fractions.split(",")):
                rng = random.Random(f"{a.seed}/{layout}/{column}/{fraction}")
                trials = [sample(leaves, fraction, rng) for _ in range(a.trials)]
                for v in shown_values(column):
                    est = sorted(seen[v] / read for read, seen in trials)
                    row = {"layout": layout, "column": column, "fraction": fraction, "value": v,
                           "true": truth[v - 1] / a.rows, "rows": trials[0][0],
                           "p5": percentile(est, 0.05), "p50": percentile(est, 0.50),
                           "p95": percentile(est, 0.95),
                           "unseen": sum(e == 0 for e in est) / len(est)}
                    if fraction == 1:
                        assert est[0] == est[-1] == row["true"], row
                    out.append(row)
                    print("{layout} {column} {fraction:.1%} of leaves ({rows} rows) value {value}: "
                          "true {true:.4%}, p5 {p5:.4%}, p50 {p50:.4%}, p95 {p95:.4%}, "
                          "unseen in {unseen:.0%} of trials".format(**row))
    if a.out:
        with open(a.out, "w") as f:
            json.dump({"args": vars(a), "estimates": out}, f, indent=1)


if __name__ == "__main__":
    main()
