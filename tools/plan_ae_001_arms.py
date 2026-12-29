#!/usr/bin/env python3
"""PLAN-AE-001-S0: does a statement's own `PLAN` clause force each arm?

Loads `plan_ae_001_data.py`'s relation on a fresh server (`cores = 1`), once a
kind, and runs each shape three ways: no clause, `PLAN STRICT (ACCESS t SCAN)`
and `PLAN STRICT (ACCESS t INDEX <index>)`. For each it keeps `ANALYZE`'s
reply and checks that step 0 names the arm asked for, marked `arm=plan`, and
that nothing was declined. The three replies are compared (R6): as sets of rows in full, and
under a LIMIT without ORDER BY - whose rows are no contract - by count and by
every row meeting the predicate; and each count against the generated data's. A two-relation join is run under both forced
orders the same way. Exits non-zero on any miss. It times nothing: a check of
the instrument, not a measurement.

    plan_ae_001_arms.py --bin kds_server --workdir D --out OUT.json [--rows 10000]
"""
import argparse
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import plan_ae_001_data as data  # noqa: E402

# name, index column, predicate, tail, the predicate over a returned row (under a LIMIT)
SHAPES = [
    ("eq-hot", "st", "st = 1", "", None),
    ("eq-rare", "st", "st = 3", "", None),
    ("eq-hot-limit", "st", "st = 1", " LIMIT 10", lambda r: r[1] == "1"),
    ("eq-rare-limit", "st", "st = 3", " LIMIT 10", lambda r: r[1] == "3"),
    ("eq-zipf-top", "zp", "zp = 1", "", None),
    ("eq-uniform", "un", "un = 50", "", None),
    ("range-ladder", "ld", "ld BETWEEN 1 AND 5", "", None),
    ("range-ladder-wide", "ld", "ld BETWEEN 7 AND 9", "", None),
]
WALKS, INDEXED = ("Scan", "FilterScan"), ("IndexProbe", "IndexRange")


def fetch(conn, sql):
    got, _, error = conn.fetch(sql)
    if error is not None:
        raise SystemExit(f"refused: {sql}: {error}")
    return got


def analyze(conn, sql):
    return [" ".join(str(v) for v in r) for r in fetch(conn, "ANALYZE " + sql)]


def step_line(lines, n):
    """Step `n` as it ran; the plan's own line of it carries no `opens=`."""
    found = [x for x in lines if x.startswith(f"step {n} ") and " opens=" in x]
    if len(found) != 1:
        raise SystemExit(f"no single step {n} in {lines}")
    return found[0]


def field(line, name):
    return next((int(w.split("=")[1]) for w in line.split() if w.startswith(name + "=")), None)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--bin", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--rows", type=int, default=10_000)
    a = ap.parse_args()
    result, misses = {"rows": a.rows, "host": dk_close.host_state(), "cells": []}, []
    server = dk_close.Server(a.bin, a.workdir, "arms", 25560, 1, [2])
    try:
        conn = server.conn()
        rows = data.rows(a.rows, "scattered")
        conn.execute("CREATE TABLE small (id int64 PRIMARY KEY, name int64) BTREE")
        conn.execute("INSERT INTO small VALUES (1, 10), (2, 20), (3, 30)")
        for kind in data.KINDS:
            t = "t_" + kind.lower()
            t0 = time.time()
            data.create(conn, t, kind, "narrow")
            data.load(conn, t, rows, "narrow")
            data.index(conn, t)
            result[f"load_s_{kind}"] = round(time.time() - t0, 2)
            for name, column, where, tail, holds in SHAPES:
                sql = f"SELECT id, st, v FROM {t} WHERE {where}{tail}"
                clauses = {"none": "", "scan": f" PLAN STRICT (ACCESS {t} SCAN)",
                           "index": f" PLAN STRICT (ACCESS {t} INDEX {t}_{column})"}
                replies = {}
                for arm, clause in clauses.items():
                    lines = analyze(conn, sql + clause)
                    step = step_line(lines, 0)
                    took = step.split()[2]
                    replies[arm] = fetch(conn, sql + clause)
                    result["cells"].append({"kind": kind, "shape": name, "arm": arm,
                                            "took": took, "returned": len(replies[arm]),
                                            "analyze": lines})
                    wanted = {"none": WALKS + INDEXED, "scan": WALKS, "index": INDEXED}[arm]
                    pinned = any(x.startswith("step 0 ") and " arm=plan" in x for x in lines)
                    if (took not in wanted or pinned != (arm != "none")
                            or any("clause_declined" in x for x in lines)):
                        misses.append(f"{t} {name} {arm}: {lines}")
                    print(f"{kind} {name} {arm}: {took} returned={len(replies[arm])} "
                          f"examined={field(step, 'examined')} pages={field(step, 'pages')} "
                          f"index_scanned={field(step, 'index_scanned')}")
                    if took in WALKS and not tail:
                        result[f"rows_per_leaf_{kind}"] = round(a.rows / field(step, "pages"), 1)
                counts = data.value_counts(column, a.rows)
                bounds = [int(w) for w in where.split() if w.isdigit()]
                due = sum(counts[bounds[0] - 1:bounds[-1]])
                if tail:
                    due = min(due, int(tail.split()[-1]))
                if any(len(r) != due for r in replies.values()):
                    misses.append(f"[quiet-wrong] {t} {name}: {due} rows are in the data")
                if holds is None:
                    agree = len({tuple(map(tuple, sorted(r))) for r in replies.values()}) == 1
                else:
                    agree = (len({len(r) for r in replies.values()}) == 1
                             and all(holds(row) for r in replies.values() for row in r))
                if not agree:
                    misses.append(f"[quiet-wrong] {t} {name}: the arms' replies differ")
            joined = {}
            for order in (("s", "x"), ("x", "s")):
                sql = (f"SELECT x.id, s.name FROM {t} AS x JOIN small AS s ON x.st = s.id WHERE x.st = 3 "
                       f"PLAN STRICT (ORDER ({', '.join(order)}))")
                lines = analyze(conn, sql)
                # A step is numbered by its written position and printed where it ran.
                ran = [x.split(" opens=")[0].split()[-1] for x in lines
                       if x.startswith("step ") and " opens=" in x]
                joined[order] = sorted(fetch(conn, sql))
                result["cells"].append({"kind": kind, "shape": "join", "arm": "-".join(order),
                                        "took": "-".join(ran), "returned": len(joined[order]),
                                        "analyze": lines})
                print(f"{kind} join order {'-'.join(order)}: ran {'-'.join(ran)}, "
                      f"returned={len(joined[order])}")
                if any("clause_declined" in x for x in lines) or tuple(ran) != order:
                    misses.append(f"{t} join {order}: {lines}")
            if len(set(map(str, joined.values()))) != 1:
                misses.append(f"[quiet-wrong] {t} join: the orders' replies differ")
        conn.close()
    finally:
        server.stop()
    result["misses"] = misses
    with open(a.out, "w") as f:
        json.dump(result, f, indent=1)
    print({k: v for k, v in result.items() if k not in ("cells", "misses")})
    print("MISS\n" + "\n".join(misses) if misses else "every arm forced; every reply agrees")
    sys.exit(1 if misses else 0)


if __name__ == "__main__":
    main()
