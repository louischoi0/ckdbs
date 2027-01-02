#!/usr/bin/env python3
"""PLAN-AG-001-S4: an index entered without its leading column (`INDEX (SKIP)`)
beside the walk it stands for and a list of every value, by how many values that
column holds (H6, Q9), and what the steps that take no `SKIP` pay (H4's cells).

  skip_cost.py --old <S3's kds_server> --new <S4's> --dir <new disk directory>
               [--loads 3] [--rounds 5] [--cell-s 0.12] [--only "no SKIP"]

Each load starts both servers and loads the same relations into both: `b` of
200,000 rows and `s` of 20,000, whose columns v<n> hold n distinct values and
whose `ts` is 1..rows shuffled. A round runs every cell of a group in turn, the
order reversed every other round; the server not being read is stopped. Replies
of a group are compared. Prints a line a cell and load, then medians over loads.
"""
import argparse
import os
import random
import signal
import statistics
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../plan-ag-001-s0"))
import index_step_probe as probe  # noqa: E402

BIG = (5, 100, 500, 1000, 1500, 2000, 4000, 10000)
SMALL = (5, 50, 100, 200, 400, 1000, 2000)


def load(c, name, n, counts):
    rnd = random.Random(11)
    ts = list(range(1, n + 1))
    rnd.shuffle(ts)
    c.execute(f"CREATE TABLE {name} (id int64 PRIMARY KEY, ts int64, "
              + ", ".join(f"v{k} int64" for k in counts) + ") BTREE")
    rows = [(i, ts[i - 1], *(rnd.randrange(k) for k in counts)) for i in range(1, n + 1)]
    for o in range(0, n, 1000):
        c.execute(f"INSERT INTO {name} VALUES " + ", ".join(map(str, rows[o:o + 1000])))


def groups():
    for t, counts, lo in (("b", BIG, 5000), ("s", SMALL, 5000)):
        for k in counts:
            q = f"SELECT id, ts FROM {t} WHERE ts BETWEEN {lo} AND {lo + 99}"
            pin = q + " PLAN STRICT (ACCESS " + t + " {})"
            cells = [("walk", "new", pin.format("SCAN")),
                     ("SKIP", "new", pin.format("INDEX x (SKIP)")),
                     ("SKIP CAP 1000000", "new", pin.format("INDEX x (SKIP) CAP 1000000"))]
            if k <= 2000:
                cells.append(("list", "new", q + f" AND v{k} IN ("
                              + ", ".join(map(str, range(k))) + ")"))
            yield f"{t}, {k} values", f"{t} (v{k}, ts)", cells
    for label, index, where in (
            ("no SKIP: 40,000 entries, one kept in ten", "b (v5, ts)", "v5 = 1 AND ts != 7 AND id < 20000"),
            ("no SKIP: 2,000 entries", "b (v100, ts)", "v100 = 7"),
            ("no SKIP: a test drops 40,000 entries", "b (v5, v100, ts)", "v5 = 1 AND ts = 7"),
            ("no SKIP: a list of 50, 100 rows", "b (v100, ts)",
             "v100 IN (" + ", ".join(map(str, range(50))) + ") AND ts BETWEEN 5000 AND 5199")):
        sql = "SELECT id, ts FROM b WHERE " + where
        yield label, index, [("S3's engine", "old", sql), ("S4's engine", "new", sql)]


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
    a.add_argument("--cell-s", type=float, default=0.12)
    a.add_argument("--only", default="")
    a.add_argument("--port", type=int, default=15990)
    o = a.parse_args()
    os.sched_setaffinity(0, {4})
    os.makedirs(o.dir)
    got = {}
    for n in range(o.loads):
        up = {}
        for i, name in enumerate(("old", "new")):
            up[name] = probe.start(getattr(o, name), os.path.join(o.dir, f"{n}-{name}"), o.port + i)
            load(up[name][1], "b", 200000, BIG)
            load(up[name][1], "s", 20000, SMALL)
            os.kill(up[name][0].pid, signal.SIGSTOP)
        try:
            for group, index, cells in groups():
                if not group.startswith(o.only):
                    continue
                used = {name for _, name, _ in cells}
                for name in used:
                    os.kill(up[name][0].pid, signal.SIGCONT)
                    up[name][1].execute("CREATE INDEX x ON " + index)
                    os.kill(up[name][0].pid, signal.SIGSTOP)
                us = {label: [] for label, _, _ in cells}
                replies = {}
                for r in range(o.rounds):
                    for label, name, sql in cells if r % 2 == 0 else cells[::-1]:
                        p, c = up[name]
                        os.kill(p.pid, signal.SIGCONT)
                        replies.setdefault(label, probe.text_of(c.execute(sql)))
                        end = time.perf_counter() + o.cell_s
                        while time.perf_counter() < end:
                            began = time.perf_counter()
                            c.execute(sql)
                            us[label].append((time.perf_counter() - began) * 1e6)
                        os.kill(p.pid, signal.SIGSTOP)
                if len({tuple(x) for x in replies.values()}) != 1:
                    sys.exit(f"{group}: the replies differ")
                for label, name, sql in cells:
                    p50, p99 = quantile(us[label], 0.5), quantile(us[label], 0.99)
                    got.setdefault((group, label), []).append((p50, p99))
                    print(f"load {n} | {group} | {label} | n={len(us[label])} p50={p50:.1f} "
                          f"p99={p99:.1f}", flush=True)
                for name in used:
                    p, c = up[name]
                    os.kill(p.pid, signal.SIGCONT)
                    if n == 0 and name == "new":
                        for label, _, sql in cells[1:3]:
                            print(f"  {label}: {probe.steps(c, sql)}")
                    c.execute("DROP INDEX x")
                    os.kill(p.pid, signal.SIGSTOP)
        finally:
            for p, _ in up.values():
                os.kill(p.pid, signal.SIGCONT)
                p.terminate()
                p.wait(60)
    print("\nmedians over the loads, us; the ratio to the group's first cell inside a load, "
          "its median and range")
    first = {}
    for (group, label), values in got.items():
        first.setdefault(group, values)
        ratio = [v[0] / w[0] for v, w in zip(values, first[group])]
        print(f"{group} | {label} | p50 {statistics.median(v[0] for v in values):.1f} "
              f"p99 {statistics.median(v[1] for v in values):.1f} | "
              f"{statistics.median(ratio):.3f} ({min(ratio):.3f}-{max(ratio):.3f})")


main()
