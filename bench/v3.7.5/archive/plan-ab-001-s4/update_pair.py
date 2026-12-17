#!/usr/bin/env python3
"""PLAN-AB-001-S4: the probe's write pairs again, interleaved.

  update_pair.py --server BIN --dir DIR [--pairs 300]

`where_const_probe.py` runs its seven folded executions and then its seven
C0-free ones, so a write's first block also pays whatever the first writes of
a server pay. Here the two forms of each pair alternate, the first of a pair
swapped each time, on the probe's own server and load. `first 7` is the median
of the first seven executions of each form, the probe's sample size. `same`
runs the C0-free text as both forms: the floor the pair is read against.
"""
import argparse
import os
import statistics
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../plan-ab-001-s0"))
import where_const_probe as probe  # noqa: E402

U, D = "UPDATE t SET n = 1 WHERE v = 5000", "DELETE FROM t WHERE v = -1"
PAIRS = [("UPDATE", U + " AND NULL IS NULL", U), ("UPDATE, same", U, U),
         ("DELETE", D + " AND NULL IS NULL", D), ("DELETE, same", D, D)]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--server", required=True)
    ap.add_argument("--dir", required=True)
    ap.add_argument("--pairs", type=int, default=300)
    a = ap.parse_args()
    p, c = probe.start(a.server, a.dir, 15987, None)
    try:
        probe.load(c, 200000)
        for name, folded, plain in PAIRS:
            ms = ([], [])
            for i in range(a.pairs):
                for which in ((0, 1) if i % 2 == 0 else (1, 0)):
                    began = time.perf_counter()
                    c.execute((folded, plain)[which])
                    ms[which].append((time.perf_counter() - began) * 1e3)
            for label, xs in zip(("with   ", "without"), ms):
                q = statistics.quantiles(xs, n=100)
                print(f"{name:13} {label} p50 {q[49]:.3f} ms  p25 {q[24]:.3f}  p99 {q[98]:.3f}  "
                      f"first 7 {statistics.median(xs[:7]):.3f}")
        c.close()
    finally:
        p.terminate()
        p.wait(60)


if __name__ == "__main__":
    main()
