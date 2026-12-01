#!/usr/bin/env python3
"""FQ's close measurement, the template half (workorder-fq-templated-transaction.md §7).

One transaction - two keyed updates, an insert, a point read - run three ways
against one server, one client:

    call    `CALL fq_trade4(a, b, c)`: one statement, one round trip
    named   BEGIN, the four statements as named statements (parsed once,
            bound by value), COMMIT: six round trips
    text    BEGIN, the four statements as text, COMMIT: six round trips

Per arm: the client's latency per transaction (every percentile from the
samples) and the server process's on-CPU time per transaction (every
thread's, `/proc/<pid>/task/*/schedstat`). Rounds interleave the arms; one
fresh server a round, pinned to CPUs 0-7. The last round's server runs with
`ash_interval_ms = 100` and its `sys.ash` and `sys.wait_stats` are kept
(`bench/README.md`, "The last run of a repeated cell collects its waits").

FQ-R7's half - a statement outside any template, base against head - is
`tools/fo_close.py --bin-a <base> --bin-b <head>`.

    tools/fq_close.py --bin <kds_server> --run-dir $HOME/bench-runs/fq-close/t --out t.json
"""

import argparse
import json
import os
import shutil
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402

ROWS = 20000
STATEMENTS = [
    "UPDATE fq_acct SET bal = bal - 1 WHERE id = {a}",
    "UPDATE fq_acct SET bal = bal + 1 WHERE id = {b}",
    "INSERT INTO fq_trade VALUES ({c}, {a}, {b})",
    "SELECT bal FROM fq_acct WHERE id = {a}",
]
TEMPLATE = ("CREATE TEMPLATE fq_trade4 (a int64, b int64, c int64) AS "
            + "; ".join(s.format(a="$a", b="$b", c="$c") for s in STATEMENTS) + "; END")
# Each named statement's text and which of (a, b, c) its holes take, in order.
NAMED = [
    ("UPDATE fq_acct SET bal = bal - 1 WHERE id = ?", "a"),
    ("UPDATE fq_acct SET bal = bal + 1 WHERE id = ?", "b"),
    ("INSERT INTO fq_trade VALUES (?, ?, ?)", "cab"),
    ("SELECT bal FROM fq_acct WHERE id = ?", "a"),
]
ARMS = ["call", "named", "text"]
PERCENTILES = [0, 25, 50, 75, 90, 99, 100]


def cpu_s(pid):
    total = 0
    for tid in os.listdir(f"/proc/{pid}/task"):
        try:
            with open(f"/proc/{pid}/task/{tid}/schedstat") as f:
                total += int(f.read().split()[0])
        except (FileNotFoundError, ProcessLookupError):
            pass
    return total / 1e9


def start(binpath, run_dir, port, cores, ash):
    shutil.rmtree(run_dir, ignore_errors=True)
    os.makedirs(run_dir)
    conf = os.path.join(run_dir, "s.conf")
    with open(conf, "w") as f:
        f.write(f"data_file = {run_dir}/d.db\nport = {port}\ncores = {cores}\n"
                f"durability = relaxed\nbuffer_pool_frames = 65536\n"
                f"log_file = s.log\nlog_dir = {run_dir}\nlog_level = warn\n")
        if ash:
            f.write("ash_interval_ms = 100\n")
    proc = subprocess.Popen(["taskset", "-c", "0-7", binpath, "--config", conf],
                            stdout=open(os.path.join(run_dir, "s.stderr"), "w"),
                            stderr=subprocess.STDOUT)
    deadline = time.time() + 60
    while True:
        try:
            return proc, kwp.Connection("127.0.0.1", port, timeout=300)
        except OSError:
            if proc.poll() is not None or time.time() > deadline:
                raise SystemExit(f"server did not listen; see {run_dir}/s.stderr")
            time.sleep(0.1)


def keys(i, base):
    return {"a": 1 + i * 7919 % ROWS, "b": 1 + (i * 7919 + 1) % ROWS, "c": base + i}


def one(c, arm, k):
    if arm == "call":
        c.execute(f"CALL fq_trade4({k['a']}, {k['b']}, {k['c']})")
        return
    c.begin()
    if arm == "named":
        for n, (_, holes) in enumerate(NAMED):
            c.execute_prepared(f"q{n}", [c.int64(k[h]) for h in holes])
    else:
        for s in STATEMENTS:
            c.execute(s.format(**k))
    c.commit()


def percentile(ordered, p):
    return ordered[min(len(ordered) - 1, max(0, -(-len(ordered) * p // 100) - 1))]


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--bin", required=True)
    p.add_argument("--run-dir", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--port", type=int, default=15741)
    p.add_argument("--cores", type=int, default=1)
    p.add_argument("--rounds", type=int, default=5)
    p.add_argument("--n", type=int, default=3000)
    args = p.parse_args()
    latency = {arm: [] for arm in ARMS}  # us, every transaction of every round
    cpu = {arm: [] for arm in ARMS}      # us a transaction, one figure a round
    waits = {}
    for r in range(args.rounds):
        last = r == args.rounds - 1
        proc, c = start(args.bin, os.path.join(args.run_dir, "srv"), args.port, args.cores, last)
        try:
            c.execute("CREATE TABLE fq_acct (id int64, sym int64, bal int64) BTREE")
            c.execute("CREATE TABLE fq_trade (id int64, src int64, dst int64) BTREE")
            for lo in range(1, ROWS + 1, 500):
                c.execute("INSERT INTO fq_acct VALUES " + ", ".join(
                    f"({i}, {i % 5000}, 1000)" for i in range(lo, min(lo + 500, ROWS + 1))))
            c.execute(TEMPLATE)
            for n, (sql, _) in enumerate(NAMED):
                c.prepare(f"q{n}", sql)
            base = 1
            for arm in ARMS:  # warm: the definition kept, the pages resident
                for i in range(200):
                    one(c, arm, keys(i, base))
                base += 200
            order = ARMS[r % 3:] + ARMS[:r % 3]
            for arm in order:
                samples = []
                before = cpu_s(proc.pid)
                for i in range(args.n):
                    k = keys(i, base)
                    t0 = time.perf_counter()
                    one(c, arm, k)
                    samples.append((time.perf_counter() - t0) * 1e6)
                cpu[arm].append((cpu_s(proc.pid) - before) / args.n * 1e6)
                latency[arm].extend(samples)
                base += args.n
            if last:
                for view in ("ash", "wait_stats"):
                    fields, rows, _, _ = c.execute(f"SELECT * FROM sys.{view}")
                    waits[view] = {"fields": [f["name"] for f in fields],
                                   "rows": [[str(x) for x in row] for row in rows]}
            try:
                c.execute("STOP")
            except (ConnectionError, kwp.KwpError, OSError):
                pass
        finally:
            try:
                proc.wait(timeout=30)
            except subprocess.TimeoutExpired:
                proc.kill()
        print(f"round {r + 1}/{args.rounds} done", flush=True)
    with open(args.out, "w") as f:
        json.dump({"cores": args.cores, "n": args.n, "rounds": args.rounds, "cpu_us": cpu,
                   "latency_us": {a: sorted(v) for a, v in latency.items()},
                   "waits_last_round": waits}, f)
    print(f"cores = {args.cores}; latency us a transaction, {args.rounds} rounds of {args.n}")
    print("| arm | round trips | " + " | ".join(f"p{x}" for x in PERCENTILES)
          + " | server CPU us/txn min / median / max |")
    print("|---|---|" + "---|" * (len(PERCENTILES) + 1))
    for arm in ARMS:
        ordered = sorted(latency[arm])
        print(f"| {arm} | {1 if arm == 'call' else 6} | "
              + " | ".join(f"{percentile(ordered, x):.0f}" for x in PERCENTILES)
              + f" | {min(cpu[arm]):.2f} / {statistics.median(cpu[arm]):.2f} / "
                f"{max(cpu[arm]):.2f} |")


if __name__ == "__main__":
    main()
