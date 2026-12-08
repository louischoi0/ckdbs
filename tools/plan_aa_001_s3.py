#!/usr/bin/env python3
"""PLAN-AA-001-S3: the read of a tuple key order over an index pinned whole.

`instructions/v3.6.0/workorder-plan-aa-001-tuple-key-order-over-an-index-probe.md`
Q5 (a): the shape alone on a built data set, base (A) against build (B),
interleaved in one window (`bench/README.md`, "A figure is relative evidence
only"). Each round starts one fresh server per arm, `cores = 1`, each pinned
to its own CPU (swapped every round), and loads three relations, `oc<n>`
(n = 10, 100, 1000): one customer (`cust = 1`) holding `n` orders and 200
others holding 20 each, interleaved through the tuple key, under one index
`oc<n>_cust (cust)`. The cells:

    asc<n>    SELECT id, pad FROM oc<n> WHERE cust = 1 ORDER BY id LIMIT 1
    desc<n>   SELECT id, pad FROM oc<n> WHERE cust = 1 ORDER BY id DESC LIMIT 1
    point     SELECT pad FROM oc1000 WHERE id = <k>      control: no arm moved

Every cell is a block of `--calls` statements on each server, A and B
alternating block by block and the arm order reversed every other round. Each
block is read by its own `sys.statement_stats` row, by delta: `calls`,
`rows_examined`, `pages`, `cpu_us` and `total_us` a call, and the client's
wall time a call. The first reply of each cell is compared across the arms.
The last round's servers sample `sys.ash` (`ash_interval_ms = 100`) and its
`sys.ash` and `sys.wait_stats` are kept.

    plan_aa_001_s3.py --bin-a A --bin-b B --workdir D --out OUT.json
                      [--rounds 5] [--calls 2000] [--heartbeat F]
"""
import argparse
import collections
import json
import os
import random
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import dk_close  # noqa: E402
from dk_close import host_state  # noqa: E402

SIZES = (10, 100, 1000)
OTHERS = 200
OTHER_ROWS = 20


def read_view(c, q):
    fields, rows, _, _ = c.execute(q)
    return [[kwp.render_value(f, v) for f, v in zip(fields, r)] for r in rows]


def stats(c):
    """`sys.statement_stats` keyed by shape text."""
    out = {}
    for text, calls, examined, pages, cpu, total in read_view(
            c, "SELECT shape_text, calls, rows_examined, pages, cpu_us, total_us "
               "FROM sys.statement_stats"):
        num = lambda v: 0 if v == "NULL" else int(v)  # noqa: E731
        out[text] = (num(calls), num(examined), num(pages), num(cpu), num(total))
    return out


def load(c, seed):
    rng = random.Random(seed)
    for n in SIZES:
        t = f"oc{n}"
        c.execute(f"CREATE TABLE {t} (id int64, cust int64, pad int64) BTREE")
        c.execute(f"CREATE INDEX {t}_cust ON {t} (cust)")
        custs = [1] * n + [2 + i % OTHERS for i in range(OTHERS * OTHER_ROWS)]
        rng.shuffle(custs)
        rows = [(i + 1, cu, i * 7) for i, cu in enumerate(custs)]
        for i in range(0, len(rows), 500):
            c.execute(f"INSERT INTO {t} VALUES " + ",".join("(%d,%d,%d)" % r for r in rows[i:i + 500]))
    return sum(n + OTHERS * OTHER_ROWS for n in SIZES)


def cells(rng, calls):
    out = []
    for n in SIZES:
        for name, direction in (("asc", ""), ("desc", " DESC")):
            sql = f"SELECT id, pad FROM oc{n} WHERE cust = 1 ORDER BY id{direction} LIMIT 1"
            out.append((f"{name}{n}", [sql] * calls))
    top = 1000 + OTHERS * OTHER_ROWS
    out.append(("point", [f"SELECT pad FROM oc1000 WHERE id = {rng.randrange(1, top + 1)}"
                          for _ in range(calls)]))
    return out


def shape_delta(before, after, calls):
    """The one shape whose calls grew by exactly `calls`."""
    hits = [(k, v) for k, v in after.items()
            if v[0] - before.get(k, (0, 0, 0, 0, 0))[0] == calls]
    if len(hits) != 1:
        raise SystemExit(f"expected one shape grown by {calls} calls, found {len(hits)}")
    k, v = hits[0]
    b = before.get(k, (0, 0, 0, 0, 0))
    d = [v[i] - b[i] for i in range(5)]
    return {"shape": k, "calls": d[0], "rows_examined": d[1] / calls, "pages": d[2] / calls,
            "cpu_us": d[3] / calls, "total_us": d[4] / calls}


def beat(path, text):
    if path:
        with open(path, "w") as f:
            f.write(f"{time.time():.0f} {text}\n")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--bin-a", required=True)
    ap.add_argument("--bin-b", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--rounds", type=int, default=5)
    ap.add_argument("--calls", type=int, default=2000)
    ap.add_argument("--cpus", default="2,4")
    ap.add_argument("--heartbeat")
    a = ap.parse_args()
    cpus = [int(x) for x in a.cpus.split(",")]
    result = {"meta": {"bin_a": a.bin_a, "bin_b": a.bin_b, "rounds": a.rounds, "calls": a.calls,
                       "sizes": SIZES, "others": OTHERS, "other_rows": OTHER_ROWS,
                       "started": time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime())},
              "rounds": [], "replies": {}, "waits": {}}
    for r in range(a.rounds):
        last = r == a.rounds - 1
        order = ["A", "B"] if r % 2 == 0 else ["B", "A"]
        bins = {"A": a.bin_a, "B": a.bin_b}
        cpu_of = {"A": cpus[r % 2], "B": cpus[1 - r % 2]}
        servers = {}
        try:
            for i, arm in enumerate(order):
                servers[arm] = dk_close.Server(
                    bins[arm], a.workdir, f"r{r}-{arm}", 25530 + i, 1, [cpu_of[arm]],
                    extra_conf="ash_interval_ms = 100\n" if last else "")
            conns = {arm: s.conn() for arm, s in servers.items()}
            rows = {arm: load(conns[arm], 7) for arm in order}
            rng = random.Random(100 + r)
            plan = cells(rng, a.calls)
            rnd = {"round": r, "order": order, "cpus": cpu_of, "host": host_state(),
                   "rows": rows, "cells": {}}
            for name, stmts in plan:
                for arm in (order if len(rnd["cells"]) % 2 == 0 else order[::-1]):
                    c = conns[arm]
                    first = read_view(c, stmts[0])
                    result["replies"].setdefault(name, {}).setdefault(arm, first)
                    before = stats(c)
                    t0 = time.perf_counter()
                    for s in stmts:
                        c.execute(s)
                    wall = (time.perf_counter() - t0) / len(stmts) * 1e6
                    d = shape_delta(before, stats(c), len(stmts))
                    d["wall_us"] = wall
                    rnd["cells"].setdefault(name, {})[arm] = d
                    beat(a.heartbeat, f"round {r} cell {name} arm {arm}")
            if last:
                for arm, c in conns.items():
                    ash = read_view(c, "SELECT state, event, class FROM sys.ash")
                    result["waits"][arm] = {
                        "ash": collections.Counter(" / ".join(x) for x in ash).most_common(),
                        "wait_stats": read_view(c, "SELECT * FROM sys.wait_stats")}
            for c in conns.values():
                c.close()
            result["rounds"].append(rnd)
        finally:
            for s in servers.values():
                s.stop()
        with open(a.out, "w") as f:
            json.dump(result, f, indent=1)
    result["meta"]["ended"] = time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime())
    result["replies_agree"] = {n: v.get("A") == v.get("B") for n, v in result["replies"].items()}
    with open(a.out, "w") as f:
        json.dump(result, f, indent=1)
    beat(a.heartbeat, "done")


if __name__ == "__main__":
    main()
