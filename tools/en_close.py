#!/usr/bin/env python3
"""EN's close A/B (workorder-en-two-core-cells.md EN-R5, EN-S4): two KDS
binaries, interleaved, on the cells EN's changes touch.

    en_close.py --out DIR --old BIN --new BIN --work DIR [--rounds 4] [--only a,b]

Each run: a fresh server from the binary copy (cores, durability from the
cell; pinned to CPUs 0-7), a fresh data file under --work (a block device),
N client processes (pinned to CPUs 8-23) each on its own KWP connection with
a named prepared statement, and a fixed count of completed operations a
client (equal work, not equal time). Per run it writes one JSON: the latency
distribution of every operation (p0 p25 p50 p95 p99 mean, ns), the
throughput, the server's CPU per operation (the sum of
/proc/<pid>/task/*/schedstat over every thread of the server, so a thread
that woke for nothing is counted), the refused-and-retried count of a
contended cell, and `sys.wait_stats` after the run. A cell whose JSON exists
is skipped, so the run resumes (watched by a watchdog the caller starts;
`status` is rewritten on every step).

Cells (name: cores, durability, clients, what one operation is):
  select-1c-<rows>:   1, group, 1: SELECT v FROM t WHERE id = ?
  upd-1c-<rows>:      1, relaxed, 1: UPDATE t SET v = v + 1 WHERE id = ?  (own row, random)
  upd-4c-relaxed:     4, relaxed, 4: the same, each client its own 1,000 rows (10,000 rows)
  upd-4c-group:       4, group, 4: the same
  hot-4c-relaxed:     4, relaxed, 4: UPDATE t SET v = v + 1 WHERE id = 1; a refusal retried at once
  hot-4c-group:       4, group, 4: the same
  hot-8c-relaxed:     8, relaxed, 8: the same
  hot-4c-strict, hot-8c-strict: the same at strict durability (1,500 and 800 operations a client)
  insert-4c-<rows>:   4, group, 4: INSERT INTO t VALUES (?, 0), disjoint keys, <rows> in all
The op count is part of the cell; see CELLS.
"""

import argparse
import json
import multiprocessing as mp
import os
import random
import signal
import socket
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import kwp  # noqa: E402

SERVER_CPUS = "0-7"
CLIENT_CPUS = "8-23"
PORT = 15793

# name: (cores, durability, clients, ops per client, rows in the table, kind)
CELLS = {}
for rows in (200, 1000, 10000):
    CELLS[f"select-1c-{rows}"] = (1, "group", 1, 60000, rows, "select")
    CELLS[f"upd-1c-{rows}"] = (1, "relaxed", 1, 40000, rows, "upd")
    CELLS[f"insert-4c-{rows}"] = (4, "group", 4, rows // 4, 0, "insert")
CELLS["upd-4c-relaxed"] = (4, "relaxed", 4, 15000, 10000, "upd")
CELLS["upd-4c-group"] = (4, "group", 4, 15000, 10000, "upd")
CELLS["hot-2c-relaxed"] = (2, "relaxed", 2, 15000, 1, "hot")
CELLS["hot-4c-relaxed"] = (4, "relaxed", 4, 15000, 1, "hot")
CELLS["hot-4c-group"] = (4, "group", 4, 15000, 1, "hot")
CELLS["hot-8c-relaxed"] = (8, "relaxed", 8, 8000, 1, "hot")
CELLS["hot-4c-strict"] = (4, "strict", 4, 1500, 1, "hot")
CELLS["hot-8c-strict"] = (8, "strict", 8, 800, 1, "hot")
WALL_CAP_S = 90.0


def pct(sorted_ns, p):
    n = len(sorted_ns)
    return sorted_ns[min(n - 1, max(0, int(round(p / 100.0 * n + 0.5)) - 1))] if p else sorted_ns[0]


def dist(lat):
    s = sorted(lat)
    return {"ops": len(s), "p0": s[0], "p25": pct(s, 25), "p50": pct(s, 50), "p95": pct(s, 95),
            "p99": pct(s, 99), "p999": pct(s, 99.9), "max": s[-1], "mean": sum(s) / len(s),
            "n_gt_10ms": sum(1 for x in s if x > 10_000_000), "n_gt_500ms": sum(1 for x in s if x > 500_000_000)}


def server_cpu_ns(pid):
    t = 0
    for d in os.listdir(f"/proc/{pid}/task"):
        try:
            t += int(open(f"/proc/{pid}/task/{d}/schedstat").read().split()[0])
        except (OSError, ValueError):
            pass
    return t


def client(idx, kind, ops, rows, nclients, barrier, q):
    c = kwp.Connection("127.0.0.1", PORT, timeout=120)
    rnd = random.Random(1000 + idx)
    I = kwp.Connection.int64
    if kind == "select":
        c.prepare("s", "SELECT v FROM t WHERE id = ?")
    elif kind == "insert":
        c.prepare("s", "INSERT INTO t (id, v) VALUES (?, ?)")
    else:
        c.prepare("s", "UPDATE t SET v = v + 1 WHERE id = ?")
    span = rows // nclients if kind == "upd" else rows
    base = idx * span
    lat, refused, attempts = [], 0, 0
    barrier.wait()
    t_start = time.perf_counter()
    for i in range(ops):
        if kind == "select":
            params = [I(rnd.randint(1, rows))]
        elif kind == "upd":
            params = [I(base + rnd.randint(1, span))]
        elif kind == "insert":
            params = [I(idx * 10_000_000 + i + 1), I(0)]
        else:
            params = [I(1)]
        t0 = time.perf_counter_ns()
        while True:
            attempts += 1
            try:
                c.execute_prepared("s", params)
                break
            except kwp.KwpError as e:
                if kind == "hot" and e.retryable:
                    refused += 1
                    continue
                raise
        lat.append(time.perf_counter_ns() - t0)
        if time.perf_counter() - t_start > WALL_CAP_S:
            break
    q.put({"idx": idx, "lat": lat, "refused": refused, "attempts": attempts,
           "elapsed": time.perf_counter() - t_start})
    c.close()


def run_one(binary, name, work, out):
    cores, dur, nclients, ops, rows, kind = CELLS[name]
    d = os.path.join(work, "srv")
    subprocess.run(["rm", "-rf", d])
    os.makedirs(d)
    conf = os.path.join(d, "kds.conf")
    with open(conf, "w") as f:
        f.write(f"data_file = {d}/kds.db\ncores = {cores}\nport = {PORT}\ndurability = {dur}\n"
                f"log_dir = {d}\nlog_file = kds.log\nlog_level = warn\nbuffer_pool_frames = 65536\n")
    srv = subprocess.Popen(["taskset", "-c", SERVER_CPUS, binary, "--config", conf],
                           stdout=open(os.path.join(d, "stdout.log"), "w"), stderr=subprocess.STDOUT)
    try:
        for _ in range(150):
            try:
                socket.create_connection(("127.0.0.1", PORT), timeout=0.5).close()
                break
            except OSError:
                time.sleep(0.2)
        else:
            raise RuntimeError("server did not start")
        # The first connection after a listen may be a probe's: settle.
        adm = kwp.Connection("127.0.0.1", PORT, timeout=120)
        adm.execute("CREATE TABLE t (id int64, v int64) BTREE")
        if rows:
            for lo in range(1, rows + 1, 500):
                vals = ",".join(f"({i},0)" for i in range(lo, min(rows, lo + 499) + 1))
                adm.execute(f"INSERT INTO t (id, v) VALUES {vals}")
        time.sleep(1.0)  # the load's checkpoint and steward settle
        ctx = mp.get_context("fork")
        barrier = ctx.Barrier(nclients + 1)
        q = ctx.Queue()
        procs = [ctx.Process(target=client, args=(i, kind, ops, rows, nclients, barrier, q))
                 for i in range(nclients)]
        for p in procs:
            p.start()
        barrier.wait()
        cpu0 = server_cpu_ns(srv.pid)
        t0 = time.perf_counter()
        res = [q.get(timeout=WALL_CAP_S + 60) for _ in procs]
        wall = time.perf_counter() - t0
        cpu1 = server_cpu_ns(srv.pid)
        for p in procs:
            p.join()
        lat = [x for r in res for x in r["lat"]]
        n = len(lat)
        row = {"cell": name, "cores": cores, "durability": dur, "clients": nclients,
               "ops_planned": ops * nclients, "wall_s": wall, "tps": n / wall,
               "srv_cpu_us_per_op": (cpu1 - cpu0) / 1000.0 / n,
               "refused": sum(r["refused"] for r in res), "attempts": sum(r["attempts"] for r in res),
               "lat_ns": dist(lat)}
        def table(sql):
            rows, _, err = adm.fetch(sql)
            return {"error": str(err)} if err else {"header": adm.last_shape[1].split(","), "rows": rows}

        if kind == "hot":
            v = adm.fetch("SELECT v FROM t WHERE id = 1")[0]
            row["final_v"] = v[0][0]
            row["verify_ok"] = int(v[0][0]) == n
        elif kind == "insert":
            v = adm.fetch("SELECT COUNT(*) FROM t")[0]
            row["verify_ok"] = int(v[0][0]) == n
        else:
            row["verify_ok"] = True
        row["wait_stats"] = table("SELECT * FROM sys.wait_stats")
        row["meta"] = table("SELECT * FROM sys.meta")
        with open(out + ".part", "w") as f:
            json.dump(row, f)
        os.rename(out + ".part", out)
    finally:
        srv.send_signal(signal.SIGTERM)
        try:
            srv.wait(timeout=15)
        except subprocess.TimeoutExpired:
            srv.kill()
            srv.wait()


def cpu_busy(seconds):
    def snap():
        v = list(map(int, open("/proc/stat").readline().split()[1:]))
        return sum(v), v[3] + v[4]
    t0, i0 = snap()
    time.sleep(seconds)
    t1, i1 = snap()
    return 100.0 * (1 - (i1 - i0) / max(1, t1 - t0))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--old", required=True)
    ap.add_argument("--new", required=True)
    ap.add_argument("--rounds", type=int, default=4)
    ap.add_argument("--only", default="")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    os.makedirs(a.work, exist_ok=True)
    open(os.path.join(a.out, "matrix.pid"), "w").write(str(os.getpid()))
    names = [n for n in CELLS if not a.only or n in a.only.split(",")]

    def st(s):
        line = time.strftime("%Y-%m-%dT%H:%M:%SZ ", time.gmtime()) + s
        open(os.path.join(a.out, "status"), "w").write(line + "\n")
        open(os.path.join(a.out, "timeline"), "a").write(line + "\n")

    for rnd in range(1, a.rounds + 1):
        for name in names:
            arms = [("old", a.old), ("new", a.new)]
            if rnd % 2 == 0:
                arms.reverse()
            for arm, binary in arms:
                tag = f"r{rnd}-{name}-{arm}"
                out = os.path.join(a.out, tag + ".json")
                if os.path.exists(out):
                    continue
                while True:
                    b = subprocess.run(["pgrep", "-f", "cc1plus|cmake --build|ctest|kds_tests|cargo build|rustc"],
                                       capture_output=True, text=True).stdout.split()
                    busy = cpu_busy(2.0)
                    if not b and busy <= 8.0:
                        break
                    st(f"gate {tag}: builds={len(b)} busy={busy:.1f}%")
                    time.sleep(4)
                with open(os.path.join(a.out, tag + ".host.txt"), "w") as f:
                    f.write(open("/proc/loadavg").read() + f"busy_pct {busy:.1f}\n")
                st(f"cell {tag}")
                try:
                    run_one(binary, name, a.work, out)
                except Exception as e:  # a failed run is recorded, never silent
                    json.dump({"failed": True, "error": repr(e)}, open(out, "w"))
    st("ALL DONE")
    open(os.path.join(a.out, "done"), "w").write("")


if __name__ == "__main__":
    main()
