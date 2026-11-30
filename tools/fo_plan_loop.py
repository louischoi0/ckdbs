#!/usr/bin/env python3
"""FO-S4's scripted client: the agent's loop over SQL, with no model in it.

instructions/v3.2.0/workorder-fo-plan-clause-templated-transaction.md §4.4,
FO-Q11 (a). Everything this script does an agent session does the same way,
through statements a user has (FO-R5): read a statement's plan as a clause,
ask the engine for advice, try the statement under each candidate clause,
and compare the shape's rows of `sys.statement_stats` by `plan_id`. It
decides nothing and adopts nothing: the last step, `CREATE PLAN`, is printed
for whoever runs it.

    tools/fo_plan_loop.py --port P "SELECT ... FROM a JOIN b ON ..." \
        [--clause "PLAN (ORDER (b, a))" ...] [--runs 20]
    tools/fo_plan_loop.py --start-server build-release/kds_server \
        --run-dir $HOME/bench-runs/fo/loop --setup setup.sql "SELECT ..."
"""

import argparse
import os
import re
import socket
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ckdbs_cli import ServerConnection  # noqa: E402  the KWP client, text replies


def start_server(binpath, run_dir, port):
    os.makedirs(run_dir, exist_ok=True)
    conf = os.path.join(run_dir, "s.conf")
    with open(conf, "w") as f:
        f.write(f"data_file = {run_dir}/d.db\nport = {port}\ncores = 1\n"
                f"durability = relaxed\nbuffer_pool_frames = 65536\n"
                f"log_file = s.log\nlog_dir = {run_dir}\nlog_level = warn\n")
    with socket.socket() as s:
        if s.connect_ex(("127.0.0.1", port)) == 0:
            raise SystemExit(f"port {port} is in use")
    err = open(os.path.join(run_dir, "s.stderr"), "w")
    return subprocess.Popen([binpath, "--config", conf], stdout=err, stderr=subprocess.STDOUT)


def connect(port, proc=None):
    deadline = time.time() + 60
    while True:
        try:
            return ServerConnection("127.0.0.1", port, timeout=300)
        except OSError:
            if (proc is not None and proc.poll() is not None) or time.time() > deadline:
                raise SystemExit("server did not listen")
            time.sleep(0.1)


def field(reply, name):
    m = re.search(name + r"=([0-9A-Za-z_]+)", reply)
    return m.group(1) if m else None


def plan_clause(reply):
    """The `plan_clause=` line of an ANALYZE reply (FO-S1, §4.2)."""
    for line in reply.replace("\\n", "\n").split("\n"):
        if line.startswith("plan_clause="):
            return line[len("plan_clause="):]
    return None


def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("statement")
    p.add_argument("--port", type=int, default=15711)
    p.add_argument("--clause", action="append", default=[],
                   help="a candidate PLAN (...) to try beside the engine's own")
    p.add_argument("--runs", type=int, default=20)
    p.add_argument("--start-server")
    p.add_argument("--run-dir")
    p.add_argument("--setup", help="a file of statements run first, one a line")
    p.add_argument("--debug", action="store_true", help="print the statistics reply raw")
    args = p.parse_args()

    proc = None
    if args.start_server:
        if not args.run_dir:
            raise SystemExit("--start-server needs --run-dir (on disk, not /tmp)")
        proc = start_server(args.start_server, args.run_dir, args.port)
    try:
        c = connect(args.port, proc)
        if args.setup:
            with open(args.setup) as f:
                for line in f:
                    if line.strip() and not line.startswith("--"):
                        c.send_command(line.strip())
        stmt = args.statement.rstrip(";")

        # 1. Read the plan as the clause that reproduces it.
        analyzed = c.send_command("ANALYZE " + stmt)
        current = plan_clause(analyzed)
        fetch_id = field(analyzed, "fetch_id")
        if current is None or fetch_id is None:
            raise SystemExit("ANALYZE gave no plan_clause: " + analyzed[:300])
        print(f"in force: {current}  (fetch_id={fetch_id})")
        # 2. Ask; nothing is applied (ADVISE PLAN, CX-S7).
        advice = c.send_command("ADVISE PLAN FOR " + stmt)
        print("advice:  ", advice.split(" plan=")[0])
        # 3. Try each candidate on its own executions: no shared object moves.
        candidates = [current] + args.clause
        for clause in candidates:
            for _ in range(args.runs):
                reply = c.send_command(stmt + " " + clause)
                if reply.startswith("ERR"):
                    print(f"{clause}: {reply}")
                    break
        # 4. Compare by plan_id, the clause's own hash (FO-S3).
        if fetch_id is not None:
            # The view's integers are signed: a fetch id past 2^63 reads negative.
            want = int(fetch_id, 16)
            wanted = {str(want), str(want - (1 << 64))}
            rows = c.send_command(
                "SELECT fetch_id, plan_id, calls, total_us, plan_source FROM sys.statement_stats "
                "WHERE kind = 'SELECT'")
            print("by plan_id:", rows[:300] if args.debug else "")
            best = None
            for row in rows.replace("\\n", "\n").split("\n")[1:]:
                parts = row.split(",")
                if len(parts) < 5 or parts[0] not in wanted or parts[1] == "0":
                    continue
                parts = parts[1:]
                plan_id, calls, total_us = parts[0], int(parts[1]), int(parts[2])
                mean = total_us / calls if calls else float("inf")
                print(f"  plan_id={plan_id} calls={calls} mean_us={mean:.1f} source={parts[3]}")
                if best is None or mean < best[1]:
                    best = (plan_id, mean)
            if best is not None:
                print(f"cheapest plan_id={best[0]}; to adopt it for every caller, state its "
                      "clause's items as CREATE PLAN ... VARIANT ... ELSE <items>")
        c.close()
    finally:
        if proc is not None:
            proc.terminate()
            proc.wait(timeout=30)


if __name__ == "__main__":
    main()
