#!/usr/bin/env python3
"""PLAN-AG-001-S1's A/B: the index step's collection against its stream.

  stream_ab.py --old <kds_server> --new <kds_server> --dir <new disk directory>
               [--rows N] [--only TEXT] [--loads 3] [--pairs 3] [--block-s 0.1]

Loads S0's probe data into each binary's own server, both on CPU 2, the client
on CPU 4; the one not being timed is stopped (SIGSTOP). Each pair times one
block of a cell on one binary and one on the other, the order swapped from
pair to pair, and prints p0, p50 and p99 a pair with the change of p50 and
p99. The whole is done `--loads` times over fresh servers and data: one
process of one binary differs from the next by up to a tenth on a cell. A cell's replies are compared between the binaries as written, order and
all. Writes nothing outside --dir.
"""
import argparse
import os
import signal
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                "../plan-ag-001-s0"))
import index_step_probe as probe  # noqa: E402

L, E, G = probe.L, probe.E, probe.G
CELLS = [
    ("CREATE INDEX x ON t (st)", [
        ("LIMIT 10 of 40,107", G + "st = 1 LIMIT 10"),
        ("LIMIT 10, no row passes", G + "st = 1 AND ts = 0 LIMIT 10")]),
    ("CREATE INDEX x ON l (w)", [
        ("LIMIT 1, 1 entry", L.format(1, "", 1)),
        ("LIMIT 1, 30 entries", L.format(30, "", 1)),
        ("LIMIT 1, 300 entries", L.format(300, "", 1)),
        ("LIMIT 1, 30 entries, none passes", "SELECT id, v FROM l WHERE w = 30 AND v = -1 LIMIT 1"),
        ("LIMIT 1, 300 entries, none passes",
         "SELECT id, v FROM l WHERE w = 300 AND v = -1 LIMIT 1")]),
    ("CREATE INDEX x ON t (u)", [
        ("EXISTS 2000 x 1", E.format("", "t.u = p.id")),
        ("EXISTS 2000 x 1, none passes", E.format("", "t.u = p.id AND t.st = 9")),
        ("NOT IN 2000 x 1", "SELECT id FROM p WHERE id NOT IN (SELECT id FROM t WHERE t.u = p.id)")]),
    ("CREATE INDEX x ON t (grp)", [
        ("EXISTS 2000 x 100", E.format("", "t.grp = p.id")),
        ("EXISTS 2000 x 100, none passes", E.format("", "t.grp = p.id AND t.st = 9"))]),
    ("CREATE INDEX x ON t (acct)", [
        ("EXISTS 99 x 2000", E.format("p.id <= 99 AND ", "t.acct = p.id"))]),
    ("CREATE INDEX x ON t (acct, kd)", [
        ("EXISTS 99 x 2000, half a key, a tenth pass",
         E.format("p.id <= 99 AND ", "t.acct = p.id AND t.grp <= 200")),
        ("EXISTS 99 x 2000, half a key, none passes",
         E.format("p.id <= 99 AND ", "t.acct = p.id AND t.st = 9"))]),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--old", required=True)
    ap.add_argument("--new", required=True)
    ap.add_argument("--dir", required=True)
    ap.add_argument("--port", type=int, default=15991)
    ap.add_argument("--rows", type=int, default=200000)
    ap.add_argument("--pairs", type=int, default=3)
    ap.add_argument("--block-s", type=float, default=0.1)
    ap.add_argument("--loads", type=int, default=3)
    ap.add_argument("--only", default="", help="cells whose label holds this")
    a = ap.parse_args()
    os.sched_setaffinity(0, {4})
    os.makedirs(a.dir)
    for load in range(1, a.loads + 1):
        print(f"\n== load {load} ==\nloadavg", open("/proc/loadavg").read().strip())
        run(a, os.path.join(a.dir, str(load)), verbose=load == 1)
    print("\nloadavg", open("/proc/loadavg").read().strip())


def run(a, directory, verbose):
    os.makedirs(directory)
    up = {}
    try:
        for i, (name, server) in enumerate((("old", a.old), ("new", a.new))):
            up[name] = probe.start(server, os.path.join(directory, name), a.port + i)
            probe.load(up[name][1], a.rows)
            os.kill(up[name][0].pid, signal.SIGSTOP)
        for ddl, cells in CELLS:
            cells = [cell for cell in cells if a.only in cell[0]]
            if not cells:
                continue
            print("\n" + ddl)
            replies = {}
            for name, (p, c) in up.items():
                os.kill(p.pid, signal.SIGCONT)
                c.execute(ddl)
                for label, sql in cells:
                    replies[label, name] = probe.text_of(c.execute(sql))
                    if verbose:
                        print(f"  {name} {label}: {probe.steps(c, sql)[-1]}")
                os.kill(p.pid, signal.SIGSTOP)
            for label, sql in cells:
                print(f"  {label}\n      {sql}\n      replies equal: "
                      f"{replies[label, 'old'] == replies[label, 'new']}")
                for pair in range(a.pairs):
                    got = {}
                    for name in ("old", "new") if pair % 2 == 0 else ("new", "old"):
                        p, c = up[name]
                        os.kill(p.pid, signal.SIGCONT)
                        for _ in range(3):
                            c.execute(sql)
                        us, end = [], time.perf_counter() + a.block_s
                        while time.perf_counter() < end:
                            began = time.perf_counter()
                            c.execute(sql)
                            us.append((time.perf_counter() - began) * 1e6)
                        os.kill(p.pid, signal.SIGSTOP)
                        us.sort()
                        got[name] = [us[0], us[len(us) // 2], us[int(len(us) * 0.99)], len(us)]
                    o, n = got["old"], got["new"]
                    print(f"      pair {pair + 1}: old {o[0]:.1f} / {o[1]:.1f} / {o[2]:.1f}   "
                          f"new {n[0]:.1f} / {n[1]:.1f} / {n[2]:.1f} us (p0/p50/p99, n={o[3]}, "
                          f"{n[3]})   p50 {100 * (n[1] / o[1] - 1):+.1f} %  "
                          f"p99 {100 * (n[2] / o[2] - 1):+.1f} %")
            for p, c in up.values():
                os.kill(p.pid, signal.SIGCONT)
                c.execute("DROP INDEX x")
                os.kill(p.pid, signal.SIGSTOP)
    finally:
        for p, c in up.values():
            os.kill(p.pid, signal.SIGCONT)
            p.terminate()
            p.wait(60)


if __name__ == "__main__":
    main()
