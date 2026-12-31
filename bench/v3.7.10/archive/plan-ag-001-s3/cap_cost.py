#!/usr/bin/env python3
"""PLAN-AG-001-S3: what `CAP n` costs where it is passed, beside the walk it
falls to and the index it bounds, and what a statement without one pays.

  cap_cost.py --old <S2's kds_server> --new <S3's> --dir <new disk directory>
              [--loads 3] [--rounds 5] [--cell-s 0.15]

Each load starts both servers and loads S0's `t` (200,000 rows). A round runs
every cell of a group in turn, the order reversed every other round; the
server not being read is stopped. Prints one line a cell and load: the p50
and p99 of the client's time over the load's rounds, in us, then the medians
over the loads and the ratios H5 asks for. Every reply of a group is compared.
"""
import argparse
import os
import signal
import statistics
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../plan-ag-001-s0"))
import index_step_probe as probe  # noqa: E402

S = "SELECT id, ts FROM t WHERE "
WALK = " PLAN STRICT (ACCESS t SCAN)"
CAP = " PLAN STRICT (ACCESS t INDEX x CAP {})"

# (group, index, WHERE, bounds): `n` of 5 % of the rows is 10,000 (H5).
GROUPS = [
    ("40,107 entries", "t (st)", "st = 1", (100, 1000, 5000, 10000, 1000000)),
    ("1,983 entries", "t (acct)", "acct = 7", (100, 1000, 1000000)),
    ("a test drops the first nine tenths of 40,107", "t (st, grp)", "st = 1 AND grp > 1800",
     (1000, 1000000)),
    ("every value of a list", "t (acct)", "acct IN (1, 2, 3, 4, 5, 6, 7, 8, 9)",
     (10000, 1000000)),
]


def quantile(us, q):
    us = sorted(us)
    return us[min(len(us) - 1, int(q * len(us)))]


def main():
    a = argparse.ArgumentParser()
    a.add_argument("--old", required=True)
    a.add_argument("--new", required=True)
    a.add_argument("--dir", required=True)
    a.add_argument("--loads", type=int, default=3)
    a.add_argument("--rounds", type=int, default=5)
    a.add_argument("--cell-s", type=float, default=0.15)
    a.add_argument("--port", type=int, default=15990)
    o = a.parse_args()
    os.sched_setaffinity(0, {4})
    os.makedirs(o.dir)
    p50 = {}
    p99 = {}
    for load in range(o.loads):
        up = {}
        for i, name in enumerate(("old", "new")):
            up[name] = probe.start(getattr(o, name), os.path.join(o.dir, f"{load}-{name}"),
                                   o.port + i)
            probe.load(up[name][1], 200000)
            os.kill(up[name][0].pid, signal.SIGSTOP)
        try:
            for group, index, where, caps in GROUPS:
                sql = S + where
                cells = [("index, S2's engine", "old", sql), ("index", "new", sql),
                         ("walk", "new", sql + WALK)]
                cells += [(f"CAP {n}", "new", sql + CAP.format(n)) for n in caps]
                for p, c in up.values():
                    os.kill(p.pid, signal.SIGCONT)
                    c.execute("CREATE INDEX x ON " + index)
                    os.kill(p.pid, signal.SIGSTOP)
                us = {label: [] for label, _, _ in cells}
                replies = {}
                for r in range(o.rounds):
                    for label, name, text in cells if r % 2 == 0 else cells[::-1]:
                        p, c = up[name]
                        os.kill(p.pid, signal.SIGCONT)
                        replies.setdefault(label, probe.text_of(c.execute(text)))
                        end = time.perf_counter() + o.cell_s
                        while time.perf_counter() < end:
                            began = time.perf_counter()
                            c.execute(text)
                            us[label].append((time.perf_counter() - began) * 1e6)
                        os.kill(p.pid, signal.SIGSTOP)
                if len({tuple(x) for x in replies.values()}) != 1:
                    sys.exit(f"{group}: the replies differ")
                for label, _, text in cells:
                    p50.setdefault((group, label), []).append(quantile(us[label], 0.5))
                    p99.setdefault((group, label), []).append(quantile(us[label], 0.99))
                    print(f"load {load} | {group} | {label} | n={len(us[label])} "
                          f"p50={p50[group, label][-1]:.1f} p99={p99[group, label][-1]:.1f}",
                          flush=True)
                for name, (p, c) in up.items():
                    os.kill(p.pid, signal.SIGCONT)
                    if load == 0 and name == "new":
                        for label, _, text in cells[1:]:
                            print(f"  {label}: {probe.steps(c, text)}")
                    c.execute("DROP INDEX x")
                    os.kill(p.pid, signal.SIGSTOP)
        finally:
            for p, _ in up.values():
                os.kill(p.pid, signal.SIGCONT)
                p.terminate()
                p.wait(60)
    print("\nmedians over the loads, us; ratios within a load, their median and range")
    for (group, label), values in p50.items():
        walk = [v / w for v, w in zip(values, p50[group, "walk"])]
        old = [v / w for v, w in zip(values, p50[group, "index, S2's engine"])]
        print(f"{group} | {label} | p50 {statistics.median(values):.1f} "
              f"p99 {statistics.median(p99[group, label]):.1f} | of the walk "
              f"{statistics.median(walk):.3f} ({min(walk):.3f}-{max(walk):.3f}) | of S2's index "
              f"{statistics.median(old):.3f} ({min(old):.3f}-{max(old):.3f})")


main()
