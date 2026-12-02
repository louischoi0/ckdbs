#!/usr/bin/env python3
"""FX-S0's counts (`instructions/v3.2.0/workorder-fx-cures-that-are-quiet-wrong.md` §4).

Three cells, each from a fresh server, `build-release`'s `kds_server`:

  append8   cores = 8, 4 sessions a core; `ins1` - every session an issued-key
            INSERT into one fresh relation; `named_ix` - a named random-key
            INSERT into one relation with an index (DK-S4's two shapes).
            Read: `refused_btree_descend` and `refused_btree_descend_stale_root`
            (KG-056) and every client error, by code.
  purgefence cores = 2: 400,000 rows, a column dropped, `PURGE DROPPED COLUMNS`
            started on one session and, `--ddl-after` seconds later, a column
            DDL (`ALTER TABLE ... ADD COLUMN`) on another (KG-465): its wait
            and its answer, and the purge's own length.
  roll      cores = 1, one bulk writer (`--bulk-batch`-row VALUES) for `--roll-seconds`
            at `relaxed`, `group` and `strict`, with one probe session doing
            single-row INSERTs into another relation; `sys.meta`'s `wal_roll_*`
            (KG-040) and the probe's latency.

A cell is run `--rounds` times; the last run sets `ash_interval_ms = 100` and
keeps `sys.ash` and `sys.wait_stats` (bench/README.md, "The last run of a
repeated cell collects its waits").

    fx_s0_census.py --bin KDS_SERVER --workdir DIR --out OUT.json [--heartbeat F]
"""
import argparse, json, os, random, shutil, subprocess, sys, threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kwp  # noqa: E402
import sys_meta  # noqa: E402

TALLIES = ["refused_btree_descend", "refused_btree_descend_stale_root",
           "refused_btree_lookup", "refused_btree_parent", "refused_index_descend",
           "refused_index_parent", "structural_reruns", "descent_hops"]
ROLL = ["wal_rolls", "wal_roll_hold_us", "wal_roll_hold_max_us", "wal_roll_sync_us",
        "wal_roll_create_us", "wal_roll_sync_gate_us", "wal_roll_blocked_waits",
        "wal_roll_blocked_wait_us"]


def pct(xs, q):
    xs = sorted(xs)
    return xs[min(len(xs) - 1, int(q / 100.0 * len(xs)))] if xs else None


def lat(xs):
    return {"ops": len(xs), **{f"p{q}": round(pct(xs, q) * 1e3, 3) if xs else None
                               for q in (0, 25, 50, 95, 99, 100)}}


class Server:
    def __init__(self, a, tag, cores, durability="relaxed", ash=False):
        self.dir = os.path.join(a.workdir, tag)
        shutil.rmtree(self.dir, ignore_errors=True)
        os.makedirs(self.dir)
        self.port = a.port
        conf = os.path.join(self.dir, "fx.conf")
        with open(conf, "w") as f:
            f.write(f"data_file = {self.dir}/fx.db\nport = {a.port}\ncores = {cores}\n"
                    f"durability = {durability}\nbuffer_pool_frames = {a.frames}\n"
                    f"log_file = fx.log\nlog_dir = {self.dir}\nlog_level = warn\n"
                    f"reactor_cpus = {','.join(str(c) for c in range(cores))}\n"
                    + ("ash_interval_ms = 100\n" if ash else ""))
        self.err = open(os.path.join(self.dir, "fx.stderr"), "w")
        self.proc = subprocess.Popen([a.bin, "--config", conf], stdout=self.err,
                                     stderr=subprocess.STDOUT)
        deadline = time.time() + 30
        while True:
            try:
                kwp.Connection("127.0.0.1", self.port, timeout=600).close()
                return
            except OSError:
                if time.time() > deadline or self.proc.poll() is not None:
                    raise SystemExit(f"server {tag} did not listen on {self.port}")
                time.sleep(0.1)

    def conn(self):
        return kwp.Connection("127.0.0.1", self.port, timeout=600)

    def stop(self):
        self.proc.terminate()
        try:
            self.proc.wait(30)
        except subprocess.TimeoutExpired:
            self.proc.kill()
        self.err.close()
        shutil.rmtree(self.dir, ignore_errors=True)


def meta(conn, names):
    _, rows, tag, _ = conn.execute("SHOW META")
    m = sys_meta.from_rows(rows, tag)
    out = {}
    for n in names:
        v = m.get("contention_" + n, m.get(n))
        out[n] = int(v) if v not in (None, "") else None
    return out


def delta(a, b):
    return {k: (b[k] - a[k]) if a[k] is not None and b[k] is not None else None for k in a}


def rows_of(conn, sql):
    try:
        f, rows, _, _ = conn.execute(sql)
        return {"fields": [x["name"] if isinstance(x, dict) else str(x) for x in f],
                "rows": [list(map(str, r)) for r in rows]}
    except kwp.KwpError as e:
        return {"error": f"{e.code:#x} {e.message}"}


def waits(conn):
    # A catalog view takes no aggregation: the rows, folded by the report.
    return {"ash": rows_of(conn, "SELECT core, state, event, class FROM sys.ash"),
            "wait_stats": rows_of(conn, "SELECT * FROM sys.wait_stats"),
            "lock_waits": rows_of(conn, "SELECT * FROM sys.lock_waits")}


def note(errors, lock, e):
    key = f"{e.code:#x}:{' '.join(str(e.message).split()[:6])}"
    with lock:
        errors[key] = errors.get(key, 0) + 1


def append8(a, shape, rnd, last):
    cores = 8
    srv = Server(a, f"ap{shape}{rnd}", cores, ash=last)
    try:
        admin = srv.conn()
        admin.execute("CREATE TABLE t (id int64, v int64, w int64) BTREE")
        if shape == "named_ix":
            admin.execute("CREATE INDEX t_v ON t (v)")
        before = meta(admin, TALLIES)
        w0 = waits(admin) if last else None
        sessions = cores * a.sessions_per_core
        errors, lock, done = {}, threading.Lock(), [0] * sessions
        ready = threading.Barrier(sessions + 1)

        def writer(i):
            c = srv.conn()
            rng = random.Random(1000 * rnd + i)
            ready.wait()
            for _ in range(a.writes):
                s = (f"INSERT INTO t VALUES ({rng.randrange(1, 1 << 40)}, {rng.randrange(1 << 40)}, 0)"
                     if shape == "named_ix" else f"INSERT INTO t (v, w) VALUES ({i}, 0)")
                try:
                    c.execute(s)
                    done[i] += 1
                except kwp.KwpError as e:
                    note(errors, lock, e)
            c.close()

        ts = [threading.Thread(target=writer, args=(i,)) for i in range(sessions)]
        for t in ts:
            t.start()
        ready.wait()
        t0 = time.time()
        for t in ts:
            t.join()
        wall = time.time() - t0
        out = {"shape": shape, "round": rnd, "sessions": sessions, "writes": sum(done),
               "wall_s": round(wall, 2), "tallies": delta(before, meta(admin, TALLIES)),
               "errors": errors}
        if last:
            out["waits_before"], out["waits_after"] = w0, waits(admin)
        admin.close()
        return out
    finally:
        srv.stop()


def purgefence(a, rnd, last):
    srv = Server(a, f"pf{rnd}", 2, ash=last)
    try:
        c1, c2 = srv.conn(), srv.conn()
        c1.execute("CREATE TABLE fx_cols (id int64, c0 int64, c1 int64, pad char(100)) BTREE SPARE 2")
        pad = "y" * 100
        t0 = time.time()
        for i in range(1, a.rows + 1, 500):
            c1.execute("INSERT INTO fx_cols VALUES " + ", ".join(
                f"({k}, {k % 1000}, {k}, '{pad}')" for k in range(i, min(i + 500, a.rows + 1))))
        load_s = time.time() - t0
        c1.execute("ALTER TABLE fx_cols DROP COLUMN c1")
        w0 = waits(c2) if last else None
        res = {}

        def purge():
            t = time.perf_counter()
            try:
                c1.execute("PURGE DROPPED COLUMNS FROM fx_cols")
                res["purge"] = "ok"
            except kwp.KwpError as e:
                res["purge"] = f"{e.code:#x} {e.message}"
            res["purge_s"] = round(time.perf_counter() - t, 3)
            res["purge_end"] = time.perf_counter()

        th = threading.Thread(target=purge)
        start = time.perf_counter()
        th.start()
        time.sleep(a.ddl_after)
        t = time.perf_counter()
        try:
            c2.execute("ALTER TABLE fx_cols ADD COLUMN c9 int64 NULL")
            res["ddl"] = "ok"
        except kwp.KwpError as e:
            res["ddl"] = f"{e.code:#x} retryable={e.retryable} {e.message}"
        ddl_end = time.perf_counter()
        res["ddl_s"] = round(ddl_end - t, 3)
        th.join()
        res["ddl_started_after_s"] = round(t - start, 3)
        res["ddl_ended_before_purge"] = ddl_end < res["purge_end"]
        del res["purge_end"]
        out = {"round": rnd, "rows": a.rows, "load_s": round(load_s, 1), **res}
        if last:
            out["waits_before"], out["waits_after"] = w0, waits(c2)
        return out
    finally:
        srv.stop()


def roll(a, durability, rnd, last):
    srv = Server(a, f"rl{durability}{rnd}", 1, durability=durability, ash=last)
    try:
        admin, bulk, probe = srv.conn(), srv.conn(), srv.conn()
        admin.execute("CREATE TABLE fx_bulk (id int64, a int64, pad char(200)) BTREE")
        admin.execute("CREATE TABLE fx_probe (id int64, a int64) BTREE")
        before = meta(admin, ROLL)
        w0 = waits(admin) if last else None
        stop = threading.Event()
        pad = "z" * 200
        stats = {"bulk_rows": 0}
        probe_lat = []

        def writer():
            k = 0
            while not stop.is_set():
                bulk.execute("INSERT INTO fx_bulk (a, pad) VALUES " +
                             ", ".join(f"({k + j}, '{pad}')" for j in range(a.bulk_batch)))
                k += a.bulk_batch
            stats["bulk_rows"] = k

        def prober():
            i = 0
            while not stop.is_set():
                t = time.perf_counter()
                probe.execute(f"INSERT INTO fx_probe (a) VALUES ({i})")
                probe_lat.append(time.perf_counter() - t)
                i += 1
                time.sleep(0.002)

        ts = [threading.Thread(target=writer), threading.Thread(target=prober)]
        for t in ts:
            t.start()
        time.sleep(a.roll_seconds)
        stop.set()
        for t in ts:
            t.join()
        out = {"durability": durability, "round": rnd, **stats,
               "roll": delta(before, meta(admin, ROLL)), "probe_ms": lat(probe_lat)}
        if last:
            out["waits_before"], out["waits_after"] = w0, waits(admin)
        return out
    finally:
        srv.stop()


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--bin", required=True)
    p.add_argument("--workdir", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--heartbeat")
    p.add_argument("--port", type=int, default=15791)
    p.add_argument("--frames", type=int, default=131072)
    p.add_argument("--cells", default="append8,purgefence,roll")
    p.add_argument("--rounds", type=int, default=3)
    p.add_argument("--sessions-per-core", type=int, default=4)
    p.add_argument("--writes", type=int, default=1500)
    p.add_argument("--rows", type=int, default=400_000)
    p.add_argument("--ddl-after", type=float, default=0.2)
    p.add_argument("--roll-seconds", type=float, default=40.0)
    p.add_argument("--bulk-batch", type=int, default=1000)
    a = p.parse_args()
    out = {"argv": sys.argv, "started_utc": time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime()),
           "cells": {}}

    def beat(msg):
        if a.heartbeat:
            with open(a.heartbeat, "w") as f:
                f.write(f"{time.time():.0f} {msg}\n")
        with open(a.out, "w") as f:
            json.dump(out, f, indent=1)
        print(msg, flush=True)

    cells = a.cells.split(",")
    for r in range(a.rounds):
        last = r == a.rounds - 1
        if "append8" in cells:
            for shape in ("ins1", "named_ix"):
                out["cells"].setdefault(f"append8_{shape}", []).append(append8(a, shape, r, last))
                beat(f"append8 {shape} round {r} done")
        if "purgefence" in cells:
            out["cells"].setdefault("purgefence", []).append(purgefence(a, r, last))
            beat(f"purgefence round {r} done")
        if "roll" in cells:
            for d in ("relaxed", "group", "strict"):
                out["cells"].setdefault(f"roll_{d}", []).append(roll(a, d, r, last))
                beat(f"roll {d} round {r} done")
    out["ended_utc"] = time.strftime("%Y-%m-%d %H:%M:%S", time.gmtime())
    beat("ALL_DONE")


if __name__ == "__main__":
    main()
