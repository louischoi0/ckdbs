#!/usr/bin/env python3
"""What `ANALYZE` and the clock leave for `CAP` and `SKIP` after S2.

  left.py --server <kds_server> --dir <new disk directory>

S0's data and server (`../plan-ag-001-s0/index_step_probe.py`); each cell is
timed for 0.5 s in blocks alternating with its group's.
"""
import argparse
import os
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../plan-ag-001-s0"))
import index_step_probe as probe  # noqa: E402

G = probe.G
W = "ts BETWEEN 5000 AND 5099"
SCAN = " PLAN STRICT (ACCESS t SCAN)"
CELLS = [
    ("CREATE INDEX x ON t (st)", [("CAP: every row of a common value, by the index", G + "st = 1"),
                                  ("CAP: the same by the walk", G + "st = 1" + SCAN)]),
    ("CREATE INDEX x ON t (st, acct)", [
        ("CAP: a key conjunct drops nine tenths", G + "st = 1 AND acct < 10"),
        ("CAP: the same by the walk", G + "st = 1 AND acct < 10" + SCAN)]),
    ("CREATE INDEX x ON t (st, ts)", [
        ("SKIP, 5 values: no leading column", G + W),
        ("SKIP, 5 values: every value by a range on it", G + "st BETWEEN 0 AND 4 AND " + W),
        ("SKIP, 5 values: every value listed", G + "st IN (0, 1, 2, 3, 4) AND " + W)]),
    ("CREATE INDEX x ON t (grp, ts)", [
        ("SKIP, 2,000 values: no leading column", G + W),
        ("SKIP, 2,000 values: every value by a range on it",
         G + "grp BETWEEN 1 AND 2000 AND " + W)]),
]

ap = argparse.ArgumentParser()
ap.add_argument("--server", required=True)
ap.add_argument("--dir", required=True)
a = ap.parse_args()
os.sched_setaffinity(0, {4})
os.makedirs(a.dir)
p, c = probe.start(a.server, os.path.join(a.dir, "one"), 15995)
try:
    probe.load(c, 200000)
    for ddl, cells in CELLS:
        c.execute(ddl)
        print("\n" + ddl)
        us = {label: [] for label, _ in cells}
        replies = [sorted(probe.text_of(c.execute(sql))) for _, sql in cells]
        for _ in range(5):
            for label, sql in cells:
                end = time.perf_counter() + 0.1
                while time.perf_counter() < end:
                    began = time.perf_counter()
                    c.execute(sql)
                    us[label].append((time.perf_counter() - began) * 1e6)
        for label, sql in cells:
            t = sorted(us[label])
            print(f"  {label}: p0 {t[0]:.0f} p50 {t[len(t) // 2]:.0f} "
                  f"p99 {t[int(len(t) * 0.99)]:.0f} us, n={len(t)}\n      {sql}\n      "
                  + probe.steps(c, sql)[-1])
        equal = all(r == replies[0] for r in replies)
        print("  replies equal:", equal)
        if not equal:
            sys.exit("the replies differ")
        c.execute("DROP INDEX x")
finally:
    p.terminate()
    p.wait(60)
