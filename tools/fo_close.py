#!/usr/bin/env python3
"""FO's close measurement (workorder-fo-plan-clause-templated-transaction.md §7).

Per-statement server CPU of a point read, a keyed update and a single-row
insert, interleaved A/B (A the commit FO opened from, B FO's head), no
clause written (FO-R6); and on B the same read and update with a clause
restating the plan they already run (a clause's own cost). Server CPU is the
server process's threads' on-CPU time over a batch, per statement; one fresh server
per arm and round, pinned to CPUs 0-7 (the host is P/E hybrid).

    tools/fo_close.py --bin-a A --bin-b B --run-dir $HOME/bench-runs/fo/close
"""

import argparse
import os
import shutil
import socket
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ckdbs_cli import ServerConnection  # noqa: E402

ROWS = 20000


def cpu_s(pid):
    """Every thread's on-CPU time, in seconds, at nanosecond resolution
    (`/proc/<pid>/task/*/schedstat`): a tick-based utime quantizes a batch of
    microsecond statements to 10 ms."""
    total = 0
    for tid in os.listdir(f"/proc/{pid}/task"):
        try:
            with open(f"/proc/{pid}/task/{tid}/schedstat") as f:
                total += int(f.read().split()[0])
        except (FileNotFoundError, ProcessLookupError):
            pass
    return total / 1e9


def start(binpath, run_dir, port):
    shutil.rmtree(run_dir, ignore_errors=True)  # a fresh volume each round
    os.makedirs(run_dir)
    conf = os.path.join(run_dir, "s.conf")
    with open(conf, "w") as f:
        f.write(f"data_file = {run_dir}/d.db\nport = {port}\ncores = 1\n"
                f"durability = relaxed\nbuffer_pool_frames = 65536\n"
                f"log_file = s.log\nlog_dir = {run_dir}\nlog_level = warn\n")
    proc = subprocess.Popen(["taskset", "-c", "0-7", binpath, "--config", conf],
                            stdout=open(os.path.join(run_dir, "s.stderr"), "w"),
                            stderr=subprocess.STDOUT)
    deadline = time.time() + 60
    while True:
        try:
            return proc, ServerConnection("127.0.0.1", port, timeout=300)
        except OSError:
            if proc.poll() is not None or time.time() > deadline:
                raise SystemExit(f"server did not listen; see {run_dir}/s.stderr")
            time.sleep(0.1)


def batch(proc, c, statements):
    before = cpu_s(proc.pid)
    for s in statements:
        reply = c.send_command(s)
        if reply.startswith("ERR"):
            raise SystemExit(f"{s}: {reply}")
    return (cpu_s(proc.pid) - before) / len(statements) * 1e6  # us a statement


def cells(n, seed):
    keys = [1 + (seed * 7919 + i * 104729) % ROWS for i in range(n)]
    return {
        "read": [f"SELECT v FROM t WHERE id = {k}" for k in keys],
        "update": [f"UPDATE t SET v = v + 1 WHERE id = {k}" for k in keys],
        "insert": [f"INSERT INTO t VALUES ({ROWS + 1 + seed * n + i}, {i})" for i in range(n)],
        "read+clause": [f"SELECT v FROM t WHERE id = {k} PLAN (ACCESS t TUPLE_KEY (POINT))"
                        for k in keys],
        "update+clause": [f"UPDATE t SET v = v + 1 WHERE id = {k} PLAN (ACCESS t TUPLE_KEY)"
                          for k in keys],
    }


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--bin-a", required=True)
    p.add_argument("--bin-b", required=True)
    p.add_argument("--run-dir", required=True)
    p.add_argument("--port", type=int, default=15721)
    p.add_argument("--rounds", type=int, default=6)
    p.add_argument("--n", type=int, default=3000)
    args = p.parse_args()
    results = {}
    for r in range(args.rounds):
        order = [("A", args.bin_a), ("B", args.bin_b)]
        if r % 2:
            order.reverse()
        for arm, binpath in order:
            proc, c = start(binpath, os.path.join(args.run_dir, arm), args.port)
            try:
                c.send_command("CREATE TABLE t (id int64, v int64) BTREE")
                for lo in range(1, ROWS + 1, 500):
                    c.send_command("INSERT INTO t VALUES " + ", ".join(
                        f"({i}, 0)" for i in range(lo, min(lo + 500, ROWS + 1))))
                work = cells(args.n, r)
                batch(proc, c, work["read"][:300])  # warm
                for cell, statements in work.items():
                    if arm == "A" and "+clause" in cell:
                        continue
                    results.setdefault((arm, cell), []).append(batch(proc, c, statements))
                try:
                    c.send_command("STOP")
                except ConnectionError:
                    pass  # the server closes the connection as it stops
            finally:
                try:
                    proc.wait(timeout=30)
                except subprocess.TimeoutExpired:
                    proc.kill()
        print(f"round {r + 1}/{args.rounds} done", flush=True)
    print("| cell | A us/stmt (median) | B us/stmt (median) | B/A |")
    print("|---|---|---|---|")
    for cell in ["read", "update", "insert"]:
        a = statistics.median(results[("A", cell)])
        b = statistics.median(results[("B", cell)])
        print(f"| {cell} | {a:.2f} | {b:.2f} | {b / a:.3f} |")
    for cell in ["read", "update"]:
        base = statistics.median(results[("B", cell)])
        withc = statistics.median(results[("B", cell + "+clause")])
        print(f"| {cell}, clause restating its plan (B) | {base:.2f} | {withc:.2f} | "
              f"{withc / base:.3f} |")
    print("rounds per cell:", {k: [round(x, 2) for x in v] for k, v in results.items()})


if __name__ == "__main__":
    main()
