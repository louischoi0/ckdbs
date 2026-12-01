#!/usr/bin/env python3
"""FP close: server CPU per statement, A/B(/A2), one fresh server per arm and round.

    tools/fp_close.py --arm A=<bin> --arm B=<bin> [--arm A2=<bin>] --workdir D --out OUT.json
                      [--rounds 5] [--scale 1.0] [--port 17655] [--pin-server 2] [--pin-driver 4]

One round = every arm once (order rotated by round). Per arm: a fresh data file
and server (cores = 1, relaxed), relation t (id int64, k int64, w int64, ts timestamp) BTREE,
60,000 rows, k = a permutation of 0..59999, index xk on k. The shapes run in a
fixed order on that server; each reports server on-CPU ns (sum of
/proc/<pid>/task/*/schedstat) over its statement loop, divided by the count,
plus wall and client-side latency percentiles. An arm named `*+ext` runs
`CREATE EXTENSION bucket` first and never uses it, except in the `walk_ext`
cell. Shapes: sel, upd, ins, updabs (SET w = ABS(w)), walk_date (a built-in
row-form conjunct DATE(ts) = ...), walk_ext (bucket.thousand(k) = 5, ext arm only).
"""
import argparse, json, os, sys, time, hashlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bn_census as bn  # noqa: E402
import kwp  # noqa: E402

N = 60000
i64 = kwp.Connection.int64
PERM = lambda i: (i * 7919) % N


def pct(xs, p):
    xs = sorted(xs)
    return xs[min(len(xs) - 1, int(p / 100 * len(xs)))]


def lat_summary(lat):
    return {"n": len(lat), **{f"p{p}_us": round(pct(lat, p) * 1e6, 1) for p in (0, 25, 50, 95, 99)}}


def timed(srv, count, fn):
    lat = []
    pid = srv.proc.pid
    c0 = bn.sched_ns(pid)
    w0 = time.perf_counter()
    for q in range(count):
        t0 = time.perf_counter()
        fn(q)
        lat.append(time.perf_counter() - t0)
    wall = time.perf_counter() - w0
    cpu = bn.sched_ns(pid) - c0
    return {"count": count, "cpu_us_per_stmt": cpu / 1000 / count, "stmts_per_s": count / wall,
            "wall_s": wall, "lat": lat_summary(lat)}


def need(arm, r, tag, rows=None):
    if not r[2].startswith(tag) or (rows is not None and len(r[1]) != rows):
        raise SystemExit(f"{arm}: unexpected {r[2]!r} rows {len(r[1])} want {tag} {rows}")


def run_arm(a, arm, binary, rnd):
    srv = bn.Server(a, arm, binary, a.port, f"r{rnd}")
    conn = srv.conn
    try:
        if arm.endswith("+ext"):
            bn.must(conn, "CREATE EXTENSION bucket", "CREATE")
        bn.must(conn, "CREATE TABLE t (id int64, k int64, w int64, ts timestamp) BTREE", "CREATE")
        day = lambda i: f"'2026-03-{1 + i % 30:02d} 12:00:00'"
        for lo in range(1, N + 1, 500):
            hi = min(N, lo + 499)
            bn.must(conn, "INSERT INTO t VALUES " + ",".join(
                f"({i},{PERM(i)},{i},{day(i)})" for i in range(lo, hi + 1)), "INSERT")
        time.sleep(1.0)
        s = a.scale
        out = {}
        P = conn.prepare
        P("sel", "SELECT * FROM t WHERE id = ?")
        P("upd", "UPDATE t SET w = w + 1 WHERE id = ?")
        P("updabs", "UPDATE t SET w = ABS(w) WHERE id = ?")
        P("ins", "INSERT INTO t VALUES (?, ?, ?, '2026-03-01 12:00:00')")
        key = lambda q: 1 + (q * 7919) % N
        ex = conn.execute_prepared
        out["sel"] = timed(srv, int(20000 * s), lambda q: need(
            arm, ex("sel", [i64(key(q))]), "SELECT", 1))
        out["upd"] = timed(srv, int(20000 * s), lambda q: need(
            arm, ex("upd", [i64(key(q))]), "UPDATED 1"))
        out["updabs"] = timed(srv, int(20000 * s), lambda q: need(
            arm, ex("updabs", [i64(key(q))]), "UPDATED 1"))
        out["ins"] = timed(srv, int(10000 * s), lambda q: need(
            arm, ex("ins", [i64(1_000_000 + q), i64(PERM(q)), i64(q)]), "INSERTED"))
        nw = max(5, int(300 * s))
        rows = {}
        def w(sql, key_):
            def f(q):
                r = conn.execute(sql)
                need(arm, r, "SELECT")
                rows[key_] = len(r[1])
            return f
        out["walk_date"] = timed(srv, nw, w("SELECT id FROM t WHERE DATE(ts) = '2026-03-05'", "walk_date"))
        out["walk_date"]["rows"] = rows["walk_date"]
        if arm.endswith("+ext"):
            out["walk_ext"] = timed(srv, nw, w("SELECT id FROM t WHERE bucket.thousand(k) = 5", "walk_ext"))
            out["walk_ext"]["rows"] = rows["walk_ext"]
        return out
    finally:
        srv.stop()

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--arm", action="append", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--rounds", type=int, default=5)
    ap.add_argument("--scale", type=float, default=1.0)
    ap.add_argument("--port", type=int, default=17655)
    ap.add_argument("--pin-server", default="2")
    ap.add_argument("--pin-driver", type=int, default=4)
    ap.add_argument("--first", type=int, default=1)
    ap.add_argument("--cores", type=int, default=1)
    ap.add_argument("--reactor-cpus", default=None)
    a = ap.parse_args()
    a.durability = "relaxed"
    a.reactor_cpus = a.reactor_cpus
    os.sched_setaffinity(0, {a.pin_driver})
    arms = [x.split("=", 1) for x in a.arm]
    os.makedirs(os.path.dirname(os.path.abspath(a.out)), exist_ok=True)
    recs = []
    for rnd in range(a.first, a.first + a.rounds):
        k = (rnd - 1) % len(arms)
        order = arms[k:] + arms[:k]
        for arm, binary in order:
            load = open("/proc/loadavg").read().split()[0]
            sha = hashlib.sha256(open(binary, "rb").read()).hexdigest()
            t0 = time.time()
            res = run_arm(a, arm, binary, rnd)
            rec = {"round": rnd, "arm": arm, "bin": binary, "sha256": sha, "load1": load,
                   "start_utc": time.strftime("%H:%M:%S", time.gmtime(t0)),
                   "wall_s": time.time() - t0, "cells": res}
            recs.append(rec)
            with open(a.out, "w") as f:
                json.dump(recs, f, indent=1)
            with open(a.out + ".beat", "w") as f:
                f.write(f"{time.time()} round {rnd} arm {arm} done\n")
            print(f"round {rnd} {arm} load {load} wall {rec['wall_s']:.0f}s " +
                  " ".join(f"{n}={c['cpu_us_per_stmt']:.1f}us" for n, c in res.items()), flush=True)


main()
