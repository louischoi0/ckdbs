#!/usr/bin/env python3
"""PLAN-AB-001's close: user instructions and cycles a statement, by `perf stat`.

  count_ab.py --arm A=BIN --arm B=BIN ... --work DIR --wal DIR [--rounds 3] [--record DIR]

`close_ab.py`'s server, load, cells and clients; `perf stat` attaches to the
server for the middle of each cell. An instruction count does not move with
where the linker put a function, and a cycle count does: an arm with the same
instructions and more cycles is laid out worse, not working more. With
--record, `perf record` instead, one file a cell and arm.
"""
import argparse
import multiprocessing as mp
import os
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import close_ab as ab  # noqa: E402

EVENTS = "cpu_core/instructions/u,cpu_core/cycles/u,cpu_core/branch-misses/u,cpu_core/L1-icache-load-misses/u"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--arm", action="append", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--wal", required=True)
    ap.add_argument("--rounds", type=int, default=3)
    ap.add_argument("--clients", type=int, default=8)
    ap.add_argument("--record")
    a = ap.parse_args()
    a.seconds = 1.6
    arms = [x.split("=", 1) for x in a.arm]
    got = {}
    for r in range(a.rounds):
        for name, binary in arms[r % len(arms):] + arms[:r % len(arms)]:
            def hook(pid, cell):
                time.sleep(0.2)
                if a.record:
                    path = os.path.join(a.record, f"{name}-{cell.replace(' ', '_')}-{r}.data")
                    cmd = ["perf", "record", "-q", "-e", "cpu_core/cycles/u", "-F", "9973", "-o", path,
                           "-p", str(pid), "--", "sleep", "1"]
                    subprocess.run(cmd, check=True, capture_output=True)
                    return None
                p = subprocess.run(["perf", "stat", "-x,", "-e", EVENTS, "-p", str(pid), "--", "sleep", "1"],
                                   capture_output=True, text=True, check=True)
                return [int(line.split(",")[0]) for line in p.stderr.splitlines() if "/u" in line]
            for cell, counts, tps in ab_cells(binary, a, r, name, hook):
                if counts:
                    got.setdefault((cell, name), []).append([x / tps for x in counts])
    names = [n for n, _ in arms]
    for cell in ab.CELLS:
        for n in names:
            runs = got.get((cell, n))
            if runs:
                m = [statistics.median(x[i] for x in runs) for i in range(4)]
                print(f"{cell:24} {n:3} {m[0]:8.0f} instructions {m[1]:8.0f} cycles "
                      f"{m[2]:6.2f} branch misses {m[3]:7.1f} icache misses")


def ab_cells(binary, a, r, name, hook):
    where, wal = os.path.join(a.work, f"count-{r}-{name}"), os.path.join(a.wal, name)
    with ab.server(binary, where, wal) as (p, c):
        for cell in ab.CELLS:
            gate, out = mp.Barrier(a.clients + 1), mp.Queue()
            ps = [mp.Process(target=ab.client, args=(cell, r * 100 + i, a.seconds, gate, out))
                  for i in range(a.clients)]
            for q in ps:
                q.start()
            gate.wait()
            counts = hook(p.pid, cell)
            n = sum(len(s) for s, _ in [out.get() for _ in ps])
            for q in ps:
                q.join()
            yield cell, counts, n / a.seconds


if __name__ == "__main__":
    main()
