#!/usr/bin/env python3
"""VHEAP-AA-001-S4's cell: what a mount costs a relation whose var-heap chain
holds emptied pages, before S4 (`--a`) and after (`--b`).

  mount.py --a <kds_server> --b <kds_server> --dir <new disk directory> [--reps 3]

One volume is made by `--a`: 10,000 rows of 3,072 B, rewritten whole once and
the driver let finish, so about half the chain is empty, then stopped. Each run
copies it, mounts it, times three single-row inserts of a spilled value (the
first walks the chain to its tail), lets the driver finish, rewrites the
relation whole once more, and reads the chain from the file.
"""
import argparse
import os
import random
import shutil
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                "../vheap-aa-001-s3"))
import plateau as p  # noqa: E402

SIZE, ROWS, PORT = 3072, 10000, 25494


def rewrite(s, rng):
    for at in range(1, ROWS + 1, 200):
        s.c.execute(f"UPDATE t SET v = {p.literal(rng, SIZE)}"
                    f" WHERE id BETWEEN {at} AND {at + 199}")
    s.settle()


def main():
    a = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--a", required=True)
    a.add_argument("--b", required=True)
    a.add_argument("--dir", required=True)
    a.add_argument("--reps", type=int, default=3)
    a = a.parse_args()
    print(time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime()), "loadavg",
          open("/proc/loadavg").read().strip())
    rng = random.Random(20261231)
    base = os.path.join(a.dir, "base")
    s = p.Server(a.a, base, PORT, 1, 15000)
    s.c.execute("CREATE TABLE t (id int64, v bytea) BTREE")
    fields, got, _, _ = s.c.execute("SELECT oid FROM sys.relation_stats WHERE name = 't'")
    owner = int(p.kwp.render_value(fields[0], got[0][0]))
    s.owner = owner
    for at in range(1, ROWS + 1, 200):
        s.c.execute("INSERT INTO t VALUES " + ", ".join(
            f"({i}, {p.literal(rng, SIZE)})" for i in range(at, at + 200)))
    rewrite(s, rng)
    p.report("at the stop", s, s.scan())
    s.stop()
    for rep in range(1, a.reps + 1):
        for name, binary in (("A", a.a), ("B", a.b)) if rep % 2 else (("B", a.b), ("A", a.a)):
            run = os.path.join(a.dir, f"run{rep}{name}")
            shutil.copytree(base, run + ".vol")
            os.sync()
            time.sleep(5)
            made = p.os.makedirs
            p.os.makedirs = lambda d: shutil.move(run + ".vol", d)
            s = p.Server(binary, run, PORT, 1, 15000)
            p.os.makedirs = made
            s.owner = owner
            took = []
            for i in range(1, 4):
                v = p.literal(rng, SIZE)
                t0 = time.perf_counter()
                s.c.execute(f"INSERT INTO t VALUES ({ROWS + i}, {v})")
                took.append((time.perf_counter() - t0) * 1e3)
            m, waited = s.settle()
            print(f"rep {rep} {name}: inserts " + ", ".join(f"{t:.2f}" for t in took)
                  + f" ms; driver {waited:.2f} s; listed {m['varheap_pages_listed']},"
                  f" set back {m['varheap_pages_set_back']}, lost {m['varheap_pages_lost']}")
            lsn = s.meta()["wal_append_lsn"]
            rewrite(s, rng)
            p.report(f"rep {rep} {name} after the rewrite (log {s.meta()['wal_append_lsn'] - lsn} B)",
                     s, s.scan())
            s.stop()
            shutil.rmtree(run)


if __name__ == "__main__":
    main()
