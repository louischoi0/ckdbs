#!/usr/bin/env python3
"""FQ-S3's premise (workorder-fq-templated-transaction.md §6.1, FQ-Q4's mark).

What a templated transaction's call pays per body statement, in the server:
one template per statement kind of §3.3, each a body of one statement, called
over KWP against a server built with the spike's counters
(`bench/v3.5.3/archive/fq-s3-premise-*/spike/`, never committed to the engine).
The spike attributes the bind of arguments into text, the parse and the
compile to the template being called and dumps them at the server's exit; this
driver adds the server process's on-CPU time per call (every thread's).

    FQ_SPIKE_OUT is set by this driver; one server per round.
    tools/fq_s3_premise.py --bin <spiked kds_server> --run-dir $HOME/bench-runs/fq-s3/run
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
from ckdbs_cli import ServerConnection  # noqa: E402

ROWS = 20000
SYMS = 5000  # rows of one `sym`: ROWS / SYMS

# kind -> (template's body, the call's arguments for the i-th call)
KINDS = {
    "point_read": ("SELECT * FROM fq_acct WHERE id = $a", lambda i, n: f"{1 + i * 7919 % ROWS}"),
    "index_read": ("SELECT * FROM fq_acct WHERE sym = $a", lambda i, n: f"{i * 7919 % SYMS}"),
    "join": ("SELECT o.id, a.bal FROM fq_owner AS o JOIN fq_acct AS a ON a.id = o.acct "
             "WHERE o.id = $a", lambda i, n: f"{1 + i * 7919 % ROWS}"),
    "keyed_update": ("UPDATE fq_acct SET bal = bal + 1 WHERE id = $a",
                     lambda i, n: f"{1 + i * 7919 % ROWS}"),
    "index_update": ("UPDATE fq_acct SET bal = bal - 1 WHERE sym = $a",
                     lambda i, n: f"{i * 7919 % SYMS}"),
    "keyed_delete": ("DELETE FROM fq_gone WHERE id = $a", lambda i, n: f"{1 + i}"),
    "insert": ("INSERT INTO fq_log VALUES ($a, $b, 100)", lambda i, n: f"{1 + i}, {i % 97}"),
}
# A body of four statements, the shape of scenario 0's trade.
TRADE = ("UPDATE fq_acct SET bal = bal - 1 WHERE id = $a; "
         "UPDATE fq_acct SET bal = bal + 1 WHERE id = $b; "
         "INSERT INTO fq_trade VALUES ($c, $a, $b); "
         "SELECT bal FROM fq_acct WHERE id = $a")


def cpu_s(pid):
    total = 0
    for tid in os.listdir(f"/proc/{pid}/task"):
        try:
            with open(f"/proc/{pid}/task/{tid}/schedstat") as f:
                total += int(f.read().split()[0])
        except (FileNotFoundError, ProcessLookupError):
            pass
    return total / 1e9


def start(binpath, run_dir, port, spike_out):
    shutil.rmtree(run_dir, ignore_errors=True)
    os.makedirs(run_dir)
    conf = os.path.join(run_dir, "s.conf")
    with open(conf, "w") as f:
        f.write(f"data_file = {run_dir}/d.db\nport = {port}\ncores = 1\n"
                f"durability = relaxed\nbuffer_pool_frames = 65536\n"
                f"log_file = s.log\nlog_dir = {run_dir}\nlog_level = warn\n")
    env = dict(os.environ, FQ_SPIKE_OUT=spike_out)
    proc = subprocess.Popen(["taskset", "-c", "0-7", binpath, "--config", conf],
                            stdout=open(os.path.join(run_dir, "s.stderr"), "w"),
                            stderr=subprocess.STDOUT, env=env)
    deadline = time.time() + 60
    while True:
        try:
            return proc, ServerConnection("127.0.0.1", port, timeout=300)
        except OSError:
            if proc.poll() is not None or time.time() > deadline:
                raise SystemExit(f"server did not listen; see {run_dir}/s.stderr")
            time.sleep(0.1)


def must(c, sql):
    reply = c.send_command(sql)
    if reply.startswith("ERR"):
        raise SystemExit(f"{sql[:120]}: {reply}")
    return reply


def load(c, n):
    must(c, "CREATE TABLE fq_acct (id int64, sym int64, bal int64) BTREE")
    must(c, "CREATE INDEX fq_acct_sym ON fq_acct (sym)")
    must(c, "CREATE TABLE fq_owner (id int64, acct int64) BTREE")
    must(c, "CREATE TABLE fq_gone (id int64, v int64) BTREE")
    must(c, "CREATE TABLE fq_log (id int64, src int64, amt int64) BTREE")
    must(c, "CREATE TABLE fq_trade (id int64, src int64, dst int64) BTREE")
    for lo in range(1, ROWS + 1, 500):
        ids = range(lo, min(lo + 500, ROWS + 1))
        must(c, "INSERT INTO fq_acct VALUES " + ", ".join(f"({i}, {i % SYMS}, 1000)" for i in ids))
        must(c, "INSERT INTO fq_owner VALUES " + ", ".join(f"({i}, {i})" for i in ids))
    for lo in range(1, 2 * n + 1, 500):
        must(c, "INSERT INTO fq_gone VALUES " + ", ".join(
            f"({i}, 1)" for i in range(lo, min(lo + 500, 2 * n + 1))))
    for kind, (body, _) in KINDS.items():
        params = "a int64, b int64" if "$b" in body else "a int64"
        must(c, f"CREATE TEMPLATE fq_{kind} ({params}) AS {body}; END")
    must(c, f"CREATE TEMPLATE fq_trade4 (a int64, b int64, c int64) AS {TRADE}; END")


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--bin", required=True)
    p.add_argument("--run-dir", required=True)
    p.add_argument("--port", type=int, default=15731)
    p.add_argument("--rounds", type=int, default=3)
    p.add_argument("--n", type=int, default=3000)
    p.add_argument("--out", required=True, help="the JSON every round's figures are written to")
    args = p.parse_args()
    rounds = []
    for r in range(args.rounds):
        spike_out = os.path.join(args.run_dir, f"spike-{r}.txt")
        proc, c = start(args.bin, os.path.join(args.run_dir, "srv"), args.port, spike_out)
        cpu = {}
        try:
            load(c, args.n)
            # Warm: every template's definition kept, every page resident.
            for kind, (_, arg) in KINDS.items():
                if kind in ("keyed_delete", "insert"):
                    continue
                for i in range(200):
                    must(c, f"CALL fq_{kind}({arg(i, args.n)})")
            cells = list(KINDS.items())
            if r % 2:
                cells.reverse()
            for kind, (_, arg) in cells:
                # A delete's and an insert's keys never repeat across rounds'
                # warm calls: the measured calls start past them.
                before = cpu_s(proc.pid)
                for i in range(args.n):
                    must(c, f"CALL fq_{kind}({arg(i, args.n)})")
                cpu[kind] = (cpu_s(proc.pid) - before) / args.n * 1e6
            before = cpu_s(proc.pid)
            for i in range(args.n):
                a = 1 + i * 7919 % ROWS
                b = 1 + (i * 7919 + 1) % ROWS
                must(c, f"CALL fq_trade4({a}, {b}, {1 + i})")
            cpu["trade4"] = (cpu_s(proc.pid) - before) / args.n * 1e6
            try:
                c.send_command("STOP")
            except ConnectionError:
                pass
        finally:
            try:
                proc.wait(timeout=30)
            except subprocess.TimeoutExpired:
                proc.kill()
        spike = {}
        with open(spike_out) as f:
            for line in f:
                name, part, ns, count = line.rsplit(" ", 3)
                spike.setdefault(name.replace("CALL fq_", "").strip(), {})[part] = (
                    int(ns), int(count))
        rounds.append({"process_cpu_us_per_call": cpu, "spike": spike})
        print(f"round {r + 1}/{args.rounds} done", flush=True)
    with open(args.out, "w") as f:
        json.dump({"n": args.n, "rounds": rounds}, f, indent=1)

    # The table: per kind, medians over rounds. The spike's sums include the
    # 200 warm calls of the kinds that have them; a share is of one run's sums.
    parts = ["call_parse", "bind", "parse", "compile", "compile_where", "compile_set"]
    print("| kind | process CPU us/call | call CPU us (spike) | "
          + " | ".join(f"{x} %" for x in parts) + " |")
    print("|---|---|---|" + "---|" * len(parts))
    for kind in list(KINDS) + ["trade4"]:
        row = []
        for part in parts:
            shares = []
            for rd in rounds:
                s = rd["spike"][kind]
                shares.append(100.0 * s[part][0] / s["call_cpu"][0])
            row.append(statistics.median(shares))
        call_us = statistics.median(
            rd["spike"][kind]["call_cpu"][0] / rd["spike"][kind]["call_cpu"][1] / 1e3
            for rd in rounds)
        proc_us = statistics.median(rd["process_cpu_us_per_call"][kind] for rd in rounds)
        print(f"| {kind} | {proc_us:.2f} | {call_us:.2f} | "
              + " | ".join(f"{x:.1f}" for x in row) + " |")


if __name__ == "__main__":
    main()
