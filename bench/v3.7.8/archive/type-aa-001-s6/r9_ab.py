#!/usr/bin/env python3
"""TYPE-AA-001's close, R9: what a statement that names no new type pays.

  r9_ab.py --arm A1=BIN --arm B1=BIN ... --work DIR --wal DIR --out OUT.json
              [--rounds 2] [--seconds 1.2] [--clients 8] [--sample A1 --sample B1] [--cells a,b]

`PLAN-AB-001-S4`'s rig (`bench/v3.7.5/archive/plan-ab-001-s4/close_ab.py`: one
server CPU, `cores = 1`, `durability = relaxed`, the log on tmpfs, a closed loop
of clients on other CPUs) with this milestone's cells: the point read, the update
and the insert of R9 over integers, over a `varchar` in its cell and over one of
200 bytes in the var-heap, a join, an index range's residual and a grouped fold.
An arm named A3 is arm A's third link layout (`layouts.sh`). Round 2 runs the
arms in the reverse order. --sample runs an arm once more at the end with
`sys.ash` at 100 ms: its figures go to `sampled` and enter no median.
"""
import contextlib
import json
import multiprocessing as mp
import os
import subprocess
import sys
import time
import argparse
import hashlib

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../v3.7.5/archive/plan-ab-001-s4"))
import close_ab as ab  # noqa: E402

N = ab.ROWS
TEXTS = 20_000
LONG = "x" * 190
ab.CELLS = {
    "point int": ab.CELLS["point text"],
    "point named": None,
    "point varchar": lambda r: f"SELECT s FROM s WHERE id = {r.randint(1, TEXTS)}",
    "point spilled": lambda r: f"SELECT b FROM s WHERE id = {r.randint(1, TEXTS)}",
    "index + residual": ab.CELLS["index + residual text"],
    "join": ab.CELLS["join text"],
    "group by": lambda r: f"SELECT g, COUNT(*), SUM(n), MAX(n) FROM g WHERE id > {r.randint(0, 9)} GROUP BY g",
    "update int": ab.CELLS["update text"],
    "update varchar": lambda r: f"UPDATE s SET s = 'v{r.randint(1, 99999)}' WHERE id = {r.randint(1, TEXTS)}",
    "insert int": lambda r: f"INSERT INTO i1 VALUES ({r.randint(1, N)}, {r.randint(1, 99)})",
    "insert varchar": lambda r: f"INSERT INTO i2 VALUES ('v{r.randint(1, 99999)}', {r.randint(1, 99)})",
    "insert spilled": lambda r: f"INSERT INTO i3 VALUES ('{r.randint(10000, 99999)}{LONG}', {r.randint(1, 99)})",
}
plain = ab.server


@contextlib.contextmanager
def server(*args, **kw):
    with plain(*args, **kw) as (p, c):
        c.execute("CREATE TABLE s (id int64, s varchar, b varchar) BTREE")
        c.execute("CREATE TABLE g (id int64, g int64, n int64) BTREE")
        c.execute("CREATE TABLE i1 (id int64, v int64, k int64) BTREE")
        c.execute("CREATE TABLE i2 (id int64, v varchar, k int64) BTREE")
        c.execute("CREATE TABLE i3 (id int64, v varchar, k int64) BTREE")
        for at in range(0, TEXTS, 200):
            c.execute("INSERT INTO s VALUES " + ", ".join(f"('v{i}', '{10000 + i}{LONG}')" for i in range(at, at + 200)))
        c.execute("INSERT INTO g VALUES " + ", ".join(f"({i % 10}, {i})" for i in range(500)))
        yield p, c


ab.server = server


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--arm", action="append", required=True)
    ap.add_argument("--sample", action="append", default=[])
    ap.add_argument("--work", required=True)
    ap.add_argument("--wal", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--rounds", type=int, default=2)
    ap.add_argument("--seconds", type=float, default=1.2)
    ap.add_argument("--clients", type=int, default=8)
    ap.add_argument("--cells", help="a comma-separated part of the cells")
    a = ap.parse_args()
    if a.cells:
        ab.CELLS = {c: ab.CELLS[c] for c in a.cells.split(",")}
    arms = [x.split("=", 1) for x in a.arm]
    doc = {"args": vars(a), "runs": [], "sampled": [],
           "sha256": {n: hashlib.sha256(open(b, "rb").read()).hexdigest() for n, b in arms}}
    plan = [(r, arm, False) for r in range(a.rounds) for arm in (arms if r % 2 == 0 else arms[::-1])]
    plan += [(a.rounds, arm, True) for arm in arms if arm[0] in a.sample]
    for r, (name, binary), sampled in plan:
        load = open("/proc/loadavg").read().strip()
        builds = subprocess.run(["pgrep", "-c", "-f", "cc1plus|cmake --build|ctest"],
                                capture_output=True, text=True).stdout.strip()
        where = os.path.join(a.work, f"{r}-{name}")
        cells, waits = ab.run_arm(binary, where, os.path.join(a.wal, name), a, r, sampled)
        for f in os.listdir(where):
            if f.startswith("c.db"):
                os.remove(os.path.join(where, f))
        doc["sampled" if sampled else "runs"].append(
            {"round": r, "arm": name, "loadavg": load, "builds": builds, "cells": cells, "waits": waits})
        with open(a.out, "w") as f:
            json.dump(doc, f, indent=1)
        print(time.strftime("%H:%M:%S", time.gmtime()), r, name, "sampled" if sampled else "",
              {k: (v["tps"], v["busy"], v["refused"]) for k, v in cells.items()}, flush=True)


if __name__ == "__main__":
    mp.set_start_method("fork")
    main()
