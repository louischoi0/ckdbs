#!/usr/bin/env python3
"""PLAN-AE-002-S1: what the workload sees of a column gather behind it (H1, H2, H6).

Four arms, each a server of its own over a copy of one loaded volume:

    base     the engine before the stage, which has no gather (H2's A)
    manual   this engine, `statistics_update = manual`, no gather asked for
    auto     this engine's default: it gathers what an index names, by itself
    endless  `manual`, with 64 gathers of every column queued before each cell

`points`: one relation of `--rows` rows with an index, at a pool that holds it
and one that does not. A server runs five cells in turn: `light`, 4 sessions
that think 10 ms between statements, nine reads to one update; `paced`, the same
with no update; then `read`, `update` and `insert`, 8 sessions a core without a
pause. `c02`: `oltpc` at one warehouse and 16 terminals. `idle`: no client, the
counters and the process's writes before and after. `catalog`: 1,000 relations
of an index each and no client: what core 0's longest hold was under `auto`'s look
at them, against `manual`.

The log is on tmpfs (`DEV-TMPFS`): a write cell then reads the engine and not
the drive's cache, and syncs end at once, which gives a gather the most chances
to take a step. The data file is on the disk of `--workdir`.

The arms are interleaved, their order rotated by round. In the last round ASH
samples at 100 ms and each cell keeps its `sys.wait_stats` delta.

    plan_ae_002_s1.py --base BIN --new BIN --oltpc BIN --workdir D --out F.json
                      [--rounds 3] [--only points,c02,idle,catalog] | --report F.json
"""
import argparse
import collections
import json
import multiprocessing
import os
import random
import shutil
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
from plan_ae_001_arms import fetch  # noqa: E402
from plan_ae_001_s1 import Client  # noqa: E402

ARMS = ("base", "manual", "auto", "endless")
PORT = 15671
PAD = "p" * 90
# name, cores, frames. 32 writers do not fit a pool of 2048, so four cores have 4096.
WAL = f"/dev/shm/plan-ae-002-{os.getpid()}"
CONFIGS = (("past-1c", 1, 2048), ("past-4c", 4, 4096), ("in-4c", 4, 65536))
KINDS = (("light", 5), ("paced", 5), ("read", 3), ("update", 3), ("insert", 3))


PAUSING = ("light", "paced", "updates")  # 4 sessions, 10 ms between statements; `updates` is S5's


class Server:
    def __init__(self, binary, base, work, cores, frames, extra="", new=True, update="manual"):
        self.dir = work
        shutil.rmtree(work, ignore_errors=True)
        if base:
            subprocess.run(["cp", "-r", "--reflink=auto", base, work], check=True)
            shutil.rmtree(WAL, ignore_errors=True)
            shutil.move(f"{work}/wal", WAL)
        else:
            os.makedirs(work)
        wal = WAL if base else f"{work}/wal"
        cpus = ",".join(map(str, range(cores)))
        with open(f"{work}/kds.conf", "w") as f:
            f.write(f"data_file = {work}/kds.db\nwal_dir = {wal}\nlog_dir = {work}\nlog_file = kds.log\n"
                    f"listen_address = 127.0.0.1\nport = {PORT}\nbuffer_pool_frames = {frames}\n"
                    f"durability = group\ncores = {cores}\nreactor_cpus = {cpus}\n{extra}"
                    + (f"statistics_update = {update}\n" if new else ""))
        self.proc = subprocess.Popen(["taskset", "-c", f"0-{cores - 1}", binary, "--config", f"{work}/kds.conf"],
                                     stdout=open(f"{work}/out.log", "w"), stderr=subprocess.STDOUT)
        end = time.time() + 60
        while True:
            try:
                self.conn = Client(PORT)
                break
            except OSError:
                if time.time() > end or self.proc.poll() is not None:
                    raise SystemExit("no server: " + open(f"{work}/out.log").read()[-2000:])
                time.sleep(0.05)

    def stop(self, keep=False):
        self.conn.close()
        self.proc.terminate()
        self.proc.wait(120)
        if not keep:
            shutil.rmtree(self.dir, ignore_errors=True)
            shutil.rmtree(WAL, ignore_errors=True)


def gathers(conn):
    """The gather's words of `sys.meta`; empty on the base engine."""
    rows = fetch(conn, "SELECT * FROM sys.meta")
    out = {}
    for row in rows:
        cells = [str(c) for c in row]
        for i, c in enumerate(cells[:-1]):
            if c.startswith(("gather", "column_statistics_bytes")):
                out[c] = cells[i + 1]
    return {k: int(v) for k, v in out.items() if v.isdigit()}


def io_of(pid):
    with open(f"/proc/{pid}/io") as f:
        return {k.strip(): int(v) for k, v in (x.split(":") for x in f)}


def waits(conn):
    return {(r[0], r[1]): (int(r[2]), int(r[3])) for r in
            fetch(conn, "SELECT event, class, count, total_us FROM sys.wait_stats WHERE core IS NULL")}


def dist(lats):
    lats.sort()
    n = len(lats)
    return {"n": n, **{f"p{q}": round(lats[min(n - 1, int(q / 100 * n))] * 1e6, 1) if n else None
                       for q in (0, 25, 50, 95, 99, 99.9)}}


def session(kind, k, cpu, rows, seconds, gate, pipe):
    os.sched_setaffinity(0, {cpu})
    rng = random.Random(k)
    conn = Client(PORT)
    out = collections.defaultdict(list)
    fresh = 10_000_000 + k * 10_000_000

    def one(what):
        nonlocal fresh, conn
        key = rng.randint(1, rows)
        if what == "read":
            sql = f"SELECT id, k, v FROM t WHERE id = {key}"
        elif what == "update":
            sql = f"UPDATE t SET v = v + 1 WHERE id = {key}"
        else:
            fresh += 1
            sql = f"INSERT INTO t VALUES ({fresh}, {key % 1000}, 1, '{PAD}')"
        at = time.perf_counter()
        try:
            conn.drain(sql)
        except SystemExit:  # refused: counted, and the session begins again
            out["refused"].append(1)
            conn = Client(PORT)
            return
        took = time.perf_counter() - at
        out[what].append(took)
        if kind in PAUSING and took > 1.4e-3:
            out["slow"].append((at, took))

    one("read")
    out.clear()
    gate.wait()
    start = time.perf_counter()
    end = start + seconds
    n = 0
    while time.perf_counter() < end:
        if kind in PAUSING:
            one("update" if kind == "updates" or kind == "light" and n % 10 == 9 else "read")
            time.sleep(0.010)
        else:
            one(kind)
        n += 1
    pipe.send((time.perf_counter() - start, dict(out)))
    conn.close()


def cell(server, arm, kind, cores, rows, seconds, sampled):
    if arm == "endless":
        while True:  # to the queue's ceiling
            try:
                server.conn.execute("GATHER STATISTICS ON t ALL COLUMNS")
            except Exception:
                break
    sessions = 4 if kind in PAUSING else 8 * cores
    ctx = multiprocessing.get_context("fork")
    gate, kids = ctx.Barrier(sessions + 1), []
    for k in range(sessions):
        here, there = ctx.Pipe(False)
        p = ctx.Process(target=session, args=(kind, k, 4 + k % 20, rows, seconds, gate, there), daemon=True)
        p.start()
        there.close()
        kids.append((p, here))
    before, pid = gathers(server.conn) if arm != "base" else {}, server.proc.pid
    was = waits(server.conn) if sampled else {}
    if sampled:
        server.conn.execute("SET ASH INTERVAL_MS 100")
    dirty = [x.split()[1] for x in open("/proc/meminfo") if x.startswith(("Dirty:", "Writeback:"))]
    gate.wait(60)
    began = time.perf_counter()
    cpu, io = dk_close.cpu_ns(pid), io_of(pid)
    got = [here.recv() for _, here in kids]
    cpu, io2 = dk_close.cpu_ns(pid) - cpu, io_of(pid)
    for p, _ in kids:
        p.join()
    lats = collections.defaultdict(list)
    for _, out in got:
        for what, xs in out.items():
            lats[what] += xs
    refused = len(lats.pop("refused", []))
    slow = [[round(at - began, 3), round(took * 1e6)] for at, took in sorted(lats.pop("slow", []))]
    n = sum(map(len, lats.values()))
    res = {"refused": refused, "slow_at_s_us": slow, "dirty_writeback_kb": dirty, "tps": n / statistics.mean(g[0] for g in got), "cpu_us_op": cpu / 1e3 / n,
           "read_mb": (io2["read_bytes"] - io["read_bytes"]) / 1e6,
           "write_mb": (io2["write_bytes"] - io["write_bytes"]) / 1e6,
           "lat": {what: dist(xs) for what, xs in lats.items()}}
    if arm != "base":
        after = gathers(server.conn)
        res["gather"] = {k: v - before.get(k, 0) if k != "gather_step_us_max" else v for k, v in after.items()}
    if sampled:
        now = waits(server.conn)
        res["waits"] = {"/".join(map(str, k)): [v[0] - was.get(k, (0, 0))[0], v[1] - was.get(k, (0, 0))[1]]
                        for k, v in now.items() if v != was.get(k)}
        ash = fetch(server.conn, "SELECT state, event, class FROM sys.ash")
        res["ash"] = dict(collections.Counter("/".join(map(str, x)) for x in ash).most_common(12))
    return res


def host():
    busy = subprocess.run(["pgrep", "-c", "-f", "cc1plus|cmake --build|ctest"], capture_output=True, text=True)
    return {"loadavg": open("/proc/loadavg").read().strip(), "builds": busy.stdout.strip(),
            "at": time.strftime("%H:%M:%S", time.gmtime())}


def load(args, base, rows):
    if os.path.exists(base + ".done"):
        return
    s = Server(args.base, None, base, 1, 65536, new=False)
    s.conn.execute("CREATE TABLE t (id int64 PRIMARY KEY, k int64, v int64, pad char(100)) BTREE")
    s.conn.execute("CREATE INDEX t_k ON t (k)")
    for at in range(1, rows + 1, 500):
        s.conn.execute("INSERT INTO t VALUES " + ", ".join(
            f"({i}, {i * 7919 % 1000}, {i % 50}, '{PAD}')" for i in range(at, min(at + 500, rows + 1))))
    s.stop(keep=True)
    open(base + ".done", "w").close()


def order(args, r):
    arms = args.arms.split(",")  # an arm named twice is an A/A
    return arms[r % len(arms):] + arms[:r % len(arms)]


def points(args, out):
    base = f"{args.workdir}/base-points"
    load(args, base, args.rows)
    for r in range(args.rounds):
        for name, cores, frames in [c for c in CONFIGS if c[0] in args.configs.split(",")]:
            for arm in order(args, r):
                load_was = host()
                s = Server(args.base if arm == "base" else args.new, base, f"{args.workdir}/run", cores, frames,
                           new=arm != "base", update="auto" if arm == "auto" else "manual")
                pages = fetch(s.conn, "SELECT leaves FROM sys.relation_stats WHERE name = 't'")
                for kind, secs in [k for k in KINDS if k[0] in args.kinds.split(",")]:
                    res = cell(s, arm, kind, cores, args.rows, secs, r == args.rounds - 1)
                    out.append({"part": "points", "round": r, "config": name, "arm": arm, "kind": kind,
                                "host": load_was, "leaves": str(pages), **res})
                    save(args, out)
                s.stop()


C02 = """checkpoint_interval_ms = 15000
checkpoint_spread_percent = 90
inline_cell_width = 64
disk_queue = ring
call_yields_to_durable_commit = on
"""


def c02(args, out):
    base = f"{args.workdir}/base-c02"
    conn = f"127.0.0.1:{PORT}"
    if not os.path.exists(base + ".done"):
        s = Server(args.base, None, base, 4, 131072, C02, new=False)
        subprocess.run([args.oltpc, "load", "--engine", "kds", "--conn", conn, "--warehouses", "1", "--threads", "4",
                        "--seed", "1", "--out", f"{args.workdir}/load.json"], check=True, stdout=subprocess.DEVNULL)
        s.stop(keep=True)
        open(base + ".done", "w").close()
    for r in range(args.rounds):
        for arm in order(args, r):
            was = host()
            s = Server(args.base if arm == "base" else args.new, base, f"{args.workdir}/run", 4, 131072, C02,
                       new=arm != "base", update="auto" if arm == "auto" else "manual")
            sampled = r == args.rounds - 1
            if sampled:
                s.conn.execute("SET ASH INTERVAL_MS 100")
            if arm == "endless":
                tables = ("oc_customer", "oc_stock", "oc_order_line", "oc_orders")
                for i in range(64):
                    s.conn.execute(f"GATHER STATISTICS ON {tables[i % 4]} ALL COLUMNS")
            before = gathers(s.conn) if arm != "base" else {}
            w = waits(s.conn)
            cpu = dk_close.cpu_ns(s.proc.pid)
            subprocess.run(["taskset", "-c", "4-7", args.oltpc, "run", "--engine", "kds", "--conn", conn,
                            "--warehouses", "1", "--terminals", "16", "--rampup", "2", "--measure", "10",
                            "--seed", str(r + 1), "--templates", "mixed", "--out", f"{args.workdir}/c02.json"],
                           check=True, stdout=subprocess.DEVNULL)
            d = json.load(open(f"{args.workdir}/c02.json"))
            cpu = dk_close.cpu_ns(s.proc.pid) - cpu
            row = {"part": "c02", "round": r, "config": "c02-4c", "arm": arm, "kind": "c02", "host": was,
                   "nopm": d["throughput"]["nopm"], "tps": d["throughput"]["tpm"] / 60, "cpu_s": cpu / 1e9,
                   "failed": d["failed"],
                   "lat": {t: {"n": v["commits"], **{p: v[f"{p}_ms"] * 1000 for p in ("p50", "p95", "p99", "p999")}}
                           for t, v in d["tx"].items()}}
            if arm != "base":
                after = gathers(s.conn)
                row["gather"] = {k: v - before.get(k, 0) if k != "gather_step_us_max" else v for k, v in after.items()}
            if sampled:
                now = waits(s.conn)
                row["waits"] = {"/".join(map(str, k)): [v[0] - w.get(k, (0, 0))[0], v[1] - w.get(k, (0, 0))[1]]
                                for k, v in now.items() if v != w.get(k)}
                ash = fetch(s.conn, "SELECT state, event, class FROM sys.ash")
                row["ash"] = dict(collections.Counter("/".join(map(str, x)) for x in ash).most_common(12))
            out.append(row)
            save(args, out)
            s.stop()


def idle(args, out):
    """H6, over `--idle-s` and not an hour: the first pass, then a window with nothing written."""
    base = f"{args.workdir}/base-points"
    load(args, base, args.rows)
    for arm in ("manual", "auto"):
        s = Server(args.new, base, f"{args.workdir}/run", 1, 65536, update=arm)
        time.sleep(25)
        shown = fetch(s.conn, "SELECT gather_id, name, state, leaves_read, steps FROM sys.statistics_gathers")
        time.sleep(10)
        a, g = io_of(s.proc.pid), gathers(s.conn)
        cpu = dk_close.cpu_ns(s.proc.pid)
        time.sleep(args.idle_s)
        b, h = io_of(s.proc.pid), gathers(s.conn)
        out.append({"part": "idle", "config": "in-1c", "arm": arm, "kind": "idle", "seconds": args.idle_s,
                    "cpu_ms": (dk_close.cpu_ns(s.proc.pid) - cpu) / 1e6,
                    "write_bytes": b["write_bytes"] - a["write_bytes"], "read_bytes": b["read_bytes"] - a["read_bytes"],
                    "gathers": [list(map(str, x)) for x in shown], "first_pass": g,
                    "delta": {k: h[k] - g[k] for k in h}})
        save(args, out)
        s.stop()


def catalog(args, out):
    base = f"{args.workdir}/base-catalog"
    if not os.path.exists(base + ".done"):
        s = Server(args.base, None, base, 1, 65536, new=False)
        for i in range(1000):
            s.conn.execute(f"CREATE TABLE c{i} (id int64, k int64, v int64) BTREE")
            s.conn.execute(f"CREATE INDEX c{i}_k ON c{i} (k)")
        s.stop(keep=True)
        open(base + ".done", "w").close()
    for r in range(2):
        for arm in ("manual", "auto"):
            for frames in (65536, 512):
                s = Server(args.new, base, f"{args.workdir}/run", 1, frames, update=arm)
                time.sleep(12)
                meta = {str(x[1]): str(x[2]) for x in fetch(s.conn, "SELECT * FROM sys.meta")}
                out.append({"part": "catalog", "config": f"{frames}-frames", "arm": arm, "kind": "catalog", "round": r,
                            "holds": {k: v for k, v in meta.items() if k.startswith("sched_hold_")},
                            "gather": gathers(s.conn), "cpu_ms": dk_close.cpu_ns(s.proc.pid) / 1e6})
                save(args, out)
                s.stop()


def save(args, out):
    with open(args.out, "w") as f:
        json.dump(out, f, indent=1)
    with open(args.workdir + "/beat.txt", "w") as f:
        f.write(f"{time.time()} {len(out)} {out[-1]['config']} {out[-1]['arm']} {out[-1]['kind']}\n")


def report(path):
    rows = json.load(open(path))
    keys = list(dict.fromkeys((r["config"], r["kind"]) for r in rows if "lat" in r))
    for config, kind in keys:
        mine = [r for r in rows if (r["config"], r["kind"]) == (config, kind)]
        for what in mine[0]["lat"]:
            print(f"\n{config} {kind} [{what}]")
            for arm in ARMS:
                got = [r for r in mine if r["arm"] == arm]
                if not got:
                    continue
                def span(f, d=0):
                    xs = [f(r) for r in got]
                    return f"{statistics.mean(xs):,.{d}f} ({min(xs):,.{d}f}-{max(xs):,.{d}f})"
                g = [r.get("gather", {}) for r in got]
                print(f"  {arm:8} tps {span(lambda r: r['tps'])}  p50 {span(lambda r: r['lat'][what]['p50'], 1)}"
                      f"  p99 {span(lambda r: r['lat'][what]['p99'], 1)}"
                      + f"  refused {[r.get('refused', r.get('failed')) for r in got]}" + (f"  steps {[x.get('gather_steps') for x in g]} looks {[x.get('gather_looks') for x in g]}"
                         f" published {[x.get('gathers_published') for x in g]}"
                         f" max_us {[x.get('gather_step_us_max') for x in g]}" if arm != "base" else ""))
    for r in rows:
        if "lat" not in r:
            print("\n" + r["part"], json.dumps(r))


def main():
    p = argparse.ArgumentParser()
    for a in ("base", "new", "oltpc", "workdir", "out", "report"):
        p.add_argument("--" + a)
    p.add_argument("--rounds", type=int, default=3)
    p.add_argument("--rows", type=int, default=400_000)
    p.add_argument("--configs", default=",".join(c[0] for c in CONFIGS))
    p.add_argument("--arms", default=",".join(ARMS))
    p.add_argument("--kinds", default=",".join(k[0] for k in KINDS))
    p.add_argument("--idle-s", type=int, default=60)
    p.add_argument("--only", default="points,c02,idle,catalog")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    os.makedirs(args.workdir, exist_ok=True)
    out = []
    for part in args.only.split(","):
        {"points": points, "c02": c02, "idle": idle, "catalog": catalog}[part](args, out)


if __name__ == "__main__":
    main()
