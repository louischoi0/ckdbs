#!/usr/bin/env python3
"""PLAN-AE-001-S1: one relation, the index against the walk, over the share matched.

`instructions/v3.7.0/workorder-plan-ae-001-what-a-skewed-column-costs.md` S1 (H1,
H2). Each cell is a relation of `plan_ae_001_data.py`, a predicate on one of its
indexed columns, with or without `LIMIT 10`, run by three arms:

    none    no clause: the arm the engine takes today
    index   PLAN STRICT (ACCESS t INDEX t_<column>)
    scan    PLAN STRICT (ACCESS t SCAN)

`none` and `index` run one plan, so their difference is the run's noise floor. A
round is a fresh server and a fresh load (`cores = 1`, the reactor on CPU 2, the
client on CPU 4); within it the arms of a cell run as adjacent blocks, their order
rotated by round and by cell. A block is `calls` statements of one session, the
same number for every arm and round, set in the first round so that a block lasts
about `--block-s` at the mean of the two arms. The client counts rows and decodes none
(`drain`), so a large reply's cost is the server's and the socket's.

Every call's row count is checked against the generated data. In the first round
(in every round of the top-up) each arm's `ANALYZE` must show the arm asked for, and its reply must be the
generated data's rows exactly (under a LIMIT, 10 of them). A miss stops the run (R6).

The last round samples: `SET ASH INTERVAL_MS 100`, and each block keeps its
`sys.wait_stats` delta and its `sys.ash` samples. `sat` cells run `SESSIONS`
processes at once, for a throughput at the core's limit. A relation not reached
within `--budget-s` is not run and is named.

    plan_ae_001_s1.py --bin kds_server --workdir D --out OUT.json [--budget-s 1200]
"""
import argparse
import collections
import json
import multiprocessing
import os
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import kwp  # noqa: E402
import plan_ae_001_data as data  # noqa: E402
from plan_ae_001_arms import INDEXED, WALKS, analyze, fetch, field, step_line  # noqa: E402

ARMS = ("none", "index", "scan")
ROUNDS = 3
SESSIONS = 4
SERVER_CPU, CLIENT_CPUS = 2, (4, 5, 6, 7)
LIMIT = 10
LOAD_FRAMES = 65536


def eq(column, values, limits=(0, LIMIT)):
    return [(column, v, v, lim) for v in values for lim in limits]


CORE = eq("st", (1, 2, 3)) + eq("ld", range(1, 10))
RANGES = [("ld", 1, hi, 0) for hi in (5, 6, 7)] + [("ld", 7, 9, 0)]
OTHERS = eq("zp", (1, 2, 5, 10, 30, 100, 1000), (0,)) + eq("un", (50,)) + [("zp", 1, 1, LIMIT)]
BIG = eq("st", (1, 2, 3)) + eq("ld", (4, 5, 6, 7, 8), (0,))
SAT = eq("st", (1, 2, 3)) + eq("ld", (5, 6, 7, 8), (0,))
TOPUP = eq("ld", range(1, 7), (LIMIT,)) + eq("zp", (2, 3, 4), (0,)) + eq("st", (2,), (0,))

# name, rows, kind, layout, width, frames, cells, saturated cells, least calls a block
RELATIONS = [
    ("n10k", 10_000, "BTREE", "scattered", "narrow", LOAD_FRAMES, CORE + RANGES + OTHERS, [], 30),
    ("n100k", 100_000, "BTREE", "scattered", "narrow", LOAD_FRAMES, CORE + RANGES + OTHERS, SAT, 30),
    ("clustered", 100_000, "BTREE", "clustered", "narrow", LOAD_FRAMES, CORE, [], 30),
    ("heap", 100_000, "HEAP", "scattered", "narrow", LOAD_FRAMES, CORE, [], 30),
    ("wide", 100_000, "BTREE", "scattered", "wide", LOAD_FRAMES, CORE, [], 30),
    ("n1m", 1_000_000, "BTREE", "scattered", "narrow", LOAD_FRAMES, BIG, [], 10),
    ("pool", 100_000, "BTREE", "scattered", "narrow", 512, BIG, [], 10),
    # The top-up, by `--only`: the LIMIT crossover at three sizes, and the shares
    # between the ladder's 3 and 10 %, each round under a placement of its own.
    ("n10k-top", 10_000, "BTREE", "scattered", "narrow", LOAD_FRAMES, TOPUP, [], 30),
    ("n100k-top", 100_000, "BTREE", "scattered", "narrow", LOAD_FRAMES, TOPUP, [], 30),
    ("heap-top", 100_000, "HEAP", "scattered", "narrow", LOAD_FRAMES, TOPUP, [], 30),
    ("n1m-top", 1_000_000, "BTREE", "scattered", "narrow", LOAD_FRAMES, TOPUP, [], 10),
]


class Client(kwp.Connection):
    """`drain`: a statement's rows counted, no field walked."""

    def __init__(self, port):
        super().__init__("127.0.0.1", port, timeout=300)
        self.mem = bytearray(1 << 20)

    def drain(self, sql):
        self.sock.sendall(kwp.frame(kwp.C_PARSE, kwp._Writer().s("").text(sql).take())
                          + kwp._QUERY_TAIL)
        mem, view = self.mem, memoryview(self.mem)
        rows = have = skip = 0
        while True:
            got = self.sock.recv_into(view[have:])
            if got == 0:
                raise ConnectionError("server closed the connection")
            have += got
            at = min(skip, have)
            skip -= at
            while skip == 0 and have - at >= 10 or (skip == 0 and have - at >= 8
                                                    and mem[at + 4] != kwp.S_ROW_BATCH):
                size, kind = struct.unpack_from("<IB", mem, at)
                if kind == kwp.S_ROW_BATCH:
                    rows += struct.unpack_from("<H", mem, at + 8)[0]
                elif kind == kwp.S_ERROR:
                    raise SystemExit(f"refused: {sql}: {bytes(mem[at:have])}")
                elif kind == kwp.S_READY:
                    if at + 4 + size != have:
                        raise SystemExit(f"bytes after S_READY: {sql}")
                    return rows
                skip = max(0, at + 4 + size - have)
                at = min(at + 4 + size, have)
            mem[:have - at] = mem[at:have]
            have -= at


def shrink(server, binary, frames):
    """The loaded volume, stopped cleanly and mounted again under `frames`: a small
    pool refuses the load's own statements (`buffer pool full`)."""
    server.proc.terminate()
    server.proc.wait(60)
    conf = os.path.join(server.dir, "dk.conf")
    with open(conf) as f:
        text = f.read().replace(f"buffer_pool_frames = {LOAD_FRAMES}\n", f"buffer_pool_frames = {frames}\n")
    with open(conf, "w") as f:
        f.write(text)
    server.proc = subprocess.Popen([binary, "--config", conf], stdout=server.err, stderr=subprocess.STDOUT)
    deadline = time.time() + 30
    while True:
        try:
            return Client(server.port)
        except OSError:
            if time.time() > deadline or server.proc.poll() is not None:
                raise SystemExit("the server did not mount again")
            time.sleep(0.1)


def cell_name(cell):
    column, lo, hi, limit = cell
    return f"{column}={lo}" + (f"..{hi}" if hi != lo else "") + (f" L{limit}" if limit else "")


def statement(table, cell, arm):
    column, lo, hi, limit = cell
    where = f"{column} = {lo}" if lo == hi else f"{column} BETWEEN {lo} AND {hi}"
    clause = {"none": "", "scan": f" PLAN STRICT (ACCESS {table} SCAN)",
              "index": f" PLAN STRICT (ACCESS {table} INDEX {table}_{column})"}[arm]
    return (f"SELECT id, {column}, v FROM {table} WHERE {where}"
            + (f" LIMIT {limit}" if limit else "") + clause)


def matched(cell, n):
    column, lo, hi, _ = cell
    return sum(data.value_counts(column, n)[lo - 1:hi])


def verify(conn, table, cell, rows):
    """R6 and the arms: `ANALYZE`'s own counts, the replies against the data."""
    column, lo, hi, limit = cell
    at = 1 + data.COLUMNS.index(column)
    truth = {(r[0], r[at], r[5]) for r in rows if lo <= r[at] <= hi}
    out = {}
    for arm in ARMS:
        sql = statement(table, cell, arm)
        lines = analyze(conn, sql)
        step = step_line(lines, 0)
        took = step.split()[2]
        if took not in (WALKS if arm == "scan" else INDEXED) or any("clause_declined" in x for x in lines):
            raise SystemExit(f"arm not taken: {sql}: {lines}")
        _, got, _, _ = conn.execute(sql)
        reply = [tuple(int.from_bytes(v, "little", signed=True) for v in r) for r in got]
        due = min(limit, len(truth)) if limit else len(truth)
        if len(reply) != due or len(set(reply)) != due or not set(reply) <= truth:
            raise SystemExit(f"[quiet-wrong] {sql}: {len(reply)} rows, {due} due")
        out[arm] = {"took": took, **{k: field(step, k) for k in ("examined", "pages", "index_scanned")}}
    return out


def read_waits(conn):
    return {(r[0], r[1]): (int(r[2]), int(r[3])) for r in
            fetch(conn, "SELECT event, class, count, total_us FROM sys.wait_stats WHERE core IS NULL")}


def newest(conn):
    got = fetch(conn, "SELECT sample_ts_us FROM sys.ash ORDER BY sample_ts_us DESC LIMIT 1")
    return int(got[0][0]) if got else 0


def disk_read(pid):
    with open(f"/proc/{pid}/io") as f:
        return next(int(x.split()[1]) for x in f if x.startswith("read_bytes"))


def summary(lats):
    lats = sorted(lats)
    return {f"p{q}": round(lats[min(len(lats) - 1, int(q / 100 * len(lats)))] * 1e6, 2)
            for q in (0, 25, 50, 95, 99)}


def run_calls(conn, sql, calls, due):
    lats = []
    for _ in range(calls):
        t = time.perf_counter()
        n = conn.drain(sql)
        lats.append(time.perf_counter() - t)
        if n != due:
            raise SystemExit(f"[quiet-wrong] {sql}: {n} rows, {due} due")
    return lats


def block(server, conn, sql, calls, due, sampled):
    run_calls(conn, sql, 2, due)
    if sampled:
        since, waits = newest(conn), read_waits(conn)
    io, cpu, own, t = disk_read(server.proc.pid), dk_close.cpu_ns(server.proc.pid), time.thread_time(), time.perf_counter()
    lats = run_calls(conn, sql, calls, due)
    wall = time.perf_counter() - t
    own = time.thread_time() - own
    out = {"calls": calls, "wall_s": wall, "qps": calls / wall, "client_us": own / calls * 1e6,
           "server_us": (dk_close.cpu_ns(server.proc.pid) - cpu) / calls / 1e3,
           "read_bytes": disk_read(server.proc.pid) - io, **summary(lats)}
    if sampled:
        after = read_waits(conn)
        out["waits"] = {" / ".join(k): [v[0] - waits.get(k, (0, 0))[0], v[1] - waits.get(k, (0, 0))[1]]
                        for k, v in after.items() if v != waits.get(k)}
        ash = fetch(conn, f"SELECT state, event, class, session_kind, late FROM sys.ash WHERE sample_ts_us > {since}")
        out["ash"] = dict(collections.Counter(" / ".join(map(str, x)) for x in ash))
    return out, lats


def sat_child(port, cpu, sql, calls, due, gate, pipe):
    os.sched_setaffinity(0, {cpu})
    conn = Client(port)
    run_calls(conn, sql, 2, due)
    gate.wait()
    t = time.perf_counter()
    lats = run_calls(conn, sql, calls, due)
    pipe.send((t, time.perf_counter(), lats))
    conn.close()


def sat_block(server, sql, calls, due):
    ctx = multiprocessing.get_context("fork")
    gate, kids = ctx.Barrier(SESSIONS + 1), []
    for cpu in CLIENT_CPUS:
        here, there = ctx.Pipe(False)
        p = ctx.Process(target=sat_child, args=(server.port, cpu, sql, calls, due, gate, there))
        p.start()
        there.close()
        kids.append((p, here))
    gate.wait(60)
    cpu, io = dk_close.cpu_ns(server.proc.pid), disk_read(server.proc.pid)
    got = [here.recv() for _, here in kids]
    cpu = dk_close.cpu_ns(server.proc.pid) - cpu
    for p, _ in kids:
        p.join()
    lats = [x for g in got for x in g[2]]
    wall = max(g[1] for g in got) - min(g[0] for g in got)
    return {"calls": len(lats), "wall_s": wall, "qps": len(lats) / wall,
            "server_us": cpu / len(lats) / 1e3, "busy": cpu / 1e9 / wall,
            "read_bytes": disk_read(server.proc.pid) - io, **summary(lats)}, lats


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--bin", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--budget-s", type=float, default=1200)
    ap.add_argument("--block-s", type=float, default=0.2)
    ap.add_argument("--only", help="comma-separated relation names")
    ap.add_argument("--heartbeat")
    a = ap.parse_args()
    os.sched_setaffinity(0, {CLIENT_CPUS[0]})
    begun = time.time()
    result = {"started": time.strftime("%F %T UTC", time.gmtime()), "sessions": SESSIONS,
              "relations": {}, "not_run": []}
    for name, n, kind, layout, width, frames, cells, sat, least in RELATIONS:
        if a.only and name not in a.only.split(","):
            continue
        if time.time() - begun > a.budget_s:
            result["not_run"].append(name)
            continue
        table, calls = "t", {}
        out = {"rows": n, "kind": kind, "layout": layout, "width": width, "frames": frames, "host": [],
               "load_s": [], "cells": {cell_name(c): {"matched": matched(c, n), "limit": c[3],
                                                      "blocks": []} for c in cells},
               "sat": {cell_name(c): {"matched": matched(c, n), "limit": c[3], "blocks": []} for c in sat}}
        result["relations"][name] = out
        pooled = collections.defaultdict(list)
        for r in range(ROUNDS):
            if r == 0 or name.endswith("-top"):
                rows = data.rows(n, layout, seed=7 + r)
            out["host"].append(dk_close.host_state())
            server = dk_close.Server(a.bin, a.workdir, name, 25560, 1, [SERVER_CPU], frames=LOAD_FRAMES)
            try:
                conn = Client(server.port)
                t0 = time.time()
                data.create(conn, table, kind, width)
                data.load(conn, table, rows, width)
                data.index(conn, table)
                out["load_s"].append(round(time.time() - t0, 2))
                if frames != LOAD_FRAMES:
                    conn.close()
                    conn = shrink(server, a.bin, frames)
                if r == ROUNDS - 1:
                    conn.execute("SET ASH INTERVAL_MS 100")
                for i, cell in enumerate(cells):
                    key = cell_name(cell)
                    due = min(cell[3] or n, matched(cell, n))
                    if r == 0 or name.endswith("-top"):
                        out["cells"][key].setdefault("arms", []).append(verify(conn, table, cell, rows))
                    if r == 0:
                        took = [run_calls(conn, statement(table, cell, x), 3, due)[1:] for x in ("index", "scan")]
                        mean = sum(map(sum, took)) / 4
                        calls[key] = max(least, min(3000, int(a.block_s / mean)))
                    shift = (r + i) % 3
                    for arm in ARMS[shift:] + ARMS[:shift]:
                        got, lats = block(server, conn, statement(table, cell, arm), calls[key], due,
                                          r == ROUNDS - 1)
                        pooled[key, arm] += lats
                        out["cells"][key]["blocks"].append({"round": r, "arm": arm, **got})
                for i, cell in enumerate(sat):
                    key = cell_name(cell)
                    due = min(cell[3] or n, matched(cell, n))
                    for arm in (("index", "scan") if (r + i) % 2 else ("scan", "index")):
                        got, lats = sat_block(server, statement(table, cell, arm), max(least, calls[key] // 2), due)
                        pooled["sat " + key, arm] += lats
                        out["sat"][key]["blocks"].append({"round": r, "arm": arm, **got})
                conn.close()
            finally:
                server.stop()
            line = f"{time.strftime('%T', time.gmtime())} {name} round {r} load {out['load_s'][-1]} s, {time.time() - begun:.0f} s in"
            print(line, flush=True)
            if a.heartbeat:
                with open(a.heartbeat, "a") as f:
                    f.write(line + "\n")
        for (key, arm), lats in pooled.items():
            home = out["sat"][key[4:]] if key.startswith("sat ") else out["cells"][key]
            home.setdefault("pooled", {})[arm] = {"ops": len(lats), **summary(lats)}
        out["host"].append(dk_close.host_state())
        with open(a.out, "w") as f:
            json.dump(result, f, indent=1)
    result["ended"] = time.strftime("%F %T UTC", time.gmtime())
    with open(a.out, "w") as f:
        json.dump(result, f, indent=1)
    print("not run:", result["not_run"] or "none")


if __name__ == "__main__":
    main()
