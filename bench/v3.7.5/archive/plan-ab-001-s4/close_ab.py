#!/usr/bin/env python3
"""PLAN-AB-001's close: the opening commit against the closing commit on
statements that hold no constant null test, where the server sets the pace:
8, 12 and 17 clients read the same throughput. Its on-CPU share is 0.75 to
0.90 all the same, so a change of its CPU shows in throughput at a discount.

  close_ab.py --arm A=BIN --arm A2=BIN --arm B=BIN --work DIR --wal DIR --out OUT.json
              [--rounds 6] [--seconds 2.5] [--clients 8]

A round runs every arm once, the order rotated. An arm is a fresh server
(`cores = 1`, `durability = relaxed`, pinned to one CPU), its data file under
--work and its log under --wal, loaded with `t` (100,000 rows, an index on v)
and `u`; then each cell for --seconds with --clients processes in a closed
loop, pinned to other CPUs. `text` cells send the statement's text each time,
so each is parsed; `named` is one prepared statement, whose parse is kept.

Kept per cell: statements a second, the latency percentiles over every
client's samples, the server's on-CPU time a statement and the on-CPU time as a
share of the window. The last round samples `sys.ash` at 100 ms and keeps
it with `sys.wait_stats`; its counts cover the whole server, load included. A
refused statement counts as a sample and is reported in `refused`.
"""
import argparse
import collections
import contextlib
import hashlib
import json
import multiprocessing as mp
import os
import random
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
import kwp  # noqa: E402

ROWS = 100_000
SERVER_CPU = 2
CLIENT_CPUS = set(range(6, os.cpu_count()))
PORT = 16391

CELLS = {
    "point text": lambda r: f"SELECT n FROM t WHERE id = {r.randint(1, ROWS)}",
    "point named": None,
    "index + residual text": lambda r: (
        f"SELECT id FROM t WHERE v = {r.randint(1, ROWS) * 10} AND (k = 1 OR k != 200) "
        "AND NOT (n = -1 OR n = -2) AND id > 0 AND 0 < id"),
    "join text": lambda r: f"SELECT t.id, u.w FROM t JOIN u ON t.id = u.id WHERE t.v = {r.randint(1, ROWS) * 10}",
    "update text": lambda r: f"UPDATE t SET n = {r.randint(1, 9)} WHERE id = {r.randint(1, ROWS)}",
    "delete of no row text": lambda r: f"DELETE FROM t WHERE id = {ROWS + r.randint(1, ROWS)}",
}


def cpu_ns(pid):
    total = 0
    for task in os.listdir(f"/proc/{pid}/task"):
        with open(f"/proc/{pid}/task/{task}/schedstat") as f:
            total += int(f.read().split()[0])
    return total


def client(cell, seed, seconds, gate, out):
    os.sched_setaffinity(0, CLIENT_CPUS)
    c = kwp.Connection("127.0.0.1", PORT, timeout=60)
    r = random.Random(seed)
    if cell == "point named":
        c.prepare("p", "SELECT n FROM t WHERE id = ?")
        one = lambda: c.execute_prepared("p", [kwp.Connection.int64(r.randint(1, ROWS))])  # noqa: E731
    else:
        one = lambda: c.execute(CELLS[cell](r))  # noqa: E731
    for _ in range(50):
        one()
    gate.wait()
    samples = []
    now = time.perf_counter()
    end = now + seconds
    refused = 0
    while now < end:
        try:
            one()
        except kwp.KwpError:
            refused += 1
        was, now = now, time.perf_counter()
        samples.append(now - was)
    c.close()
    out.put((samples, refused))


def view(c, sql):
    fields, rows, _, _ = c.execute(sql)
    return [[str(kwp.render_value(f, v)) for f, v in zip(fields, r)] for r in rows]


@contextlib.contextmanager
def server(binary, where, wal, sampled=False):
    """A fresh loaded server of `binary`: its process and one connection."""
    for d in (where, wal):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    conf = os.path.join(where, "kds.conf")
    with open(conf, "w") as f:
        f.write(f"port = {PORT}\nlisten_address = 127.0.0.1\nbuffer_pool_frames = 16384\ncores = 1\n"
                f"durability = relaxed\nwal_dir = {wal}\n")
        if sampled:
            f.write("ash_interval_ms = 100\n")
    with open(os.path.join(where, "server.out"), "w") as log:
        p = subprocess.Popen(["taskset", "-c", str(SERVER_CPU), binary, os.path.join(where, "c.db"),
                              "--config", conf, "--log-dir", where], stdout=log, stderr=log)
    try:
        for _ in range(200):
            try:
                c = kwp.Connection("127.0.0.1", PORT, timeout=60)
                break
            except OSError:
                if p.poll() is not None:
                    sys.exit(f"the server stopped: {where}/server.out")
                time.sleep(0.05)
        c.execute("CREATE TABLE t (id int64, v int64, k int64, n int64 NULL) BTREE")
        c.execute("CREATE INDEX t_by_v ON t (v)")
        c.execute("CREATE TABLE u (id int64, w int64) BTREE")
        for at in range(0, ROWS, 500):
            span = range(at + 1, at + 501)
            c.execute("INSERT INTO t VALUES " + ", ".join(f"({i * 10}, {i % 100}, {i})" for i in span))
            c.execute("INSERT INTO u VALUES " + ", ".join(f"({i})" for i in span))
        yield p, c
        c.close()
    finally:
        p.terminate()
        p.wait(60)
        shutil.rmtree(wal, ignore_errors=True)


def run_arm(binary, where, wal, a, seed, last):
    with server(binary, where, wal, sampled=last) as (p, c):
        cells = {}
        for cell in CELLS:
            gate, out = mp.Barrier(a.clients + 1), mp.Queue()
            ps = [mp.Process(target=client, args=(cell, seed * 100 + i, a.seconds, gate, out))
                  for i in range(a.clients)]
            for q in ps:
                q.start()
            gate.wait()
            c0 = cpu_ns(p.pid)
            got = [out.get() for _ in ps]
            c1 = cpu_ns(p.pid)
            for q in ps:
                q.join()
            xs = sorted(x for s, _ in got for x in s)
            at = lambda q: round(xs[min(len(xs) - 1, int(q * len(xs)))] * 1e6, 1)  # noqa: E731
            cells[cell] = {
                "tps": round(len(xs) / a.seconds), "p0": at(0), "p25": at(0.25), "p50": at(0.5),
                "p95": at(0.95), "p99": at(0.99), "cpu_us": round((c1 - c0) / 1e3 / len(xs), 3),
                "busy": round((c1 - c0) / 1e9 / a.seconds, 3), "refused": sum(r for _, r in got)}
        waits = None
        if last:
            waits = {
                "ash": {" / ".join(k): n for k, n in collections.Counter(
                    map(tuple, view(c, "SELECT state, event, class FROM sys.ash"))).items()},
                "wait_stats": view(c, "SELECT * FROM sys.wait_stats")}
        return cells, waits


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--arm", action="append", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--wal", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--rounds", type=int, default=6)
    ap.add_argument("--seconds", type=float, default=2.5)
    ap.add_argument("--clients", type=int, default=8)
    a = ap.parse_args()
    arms = [x.split("=", 1) for x in a.arm]
    doc = {"args": vars(a), "runs": [], "sha256": {
        n: hashlib.sha256(open(b, "rb").read()).hexdigest() for n, b in arms}}
    for r in range(a.rounds):
        order = arms[r % len(arms):] + arms[:r % len(arms)]
        if r >= len(arms):
            order.reverse()
        for name, binary in order:
            load = open("/proc/loadavg").read().strip()
            builds = subprocess.run(["pgrep", "-c", "-f", "cc1plus|cmake --build|ctest"],
                                    capture_output=True, text=True).stdout.strip()
            cells, waits = run_arm(binary, os.path.join(a.work, f"{r}-{name}"), os.path.join(a.wal, name),
                                   a, r, r == a.rounds - 1)
            doc["runs"].append({"round": r, "arm": name, "loadavg": load, "builds": builds,
                                "cells": cells, "waits": waits})
            with open(a.out, "w") as f:
                json.dump(doc, f, indent=1)
            print(time.strftime("%H:%M:%S", time.gmtime()), r, name,
                  {k: (v["tps"], v["p99"], v["busy"]) for k, v in cells.items()}, flush=True)


if __name__ == "__main__":
    main()
