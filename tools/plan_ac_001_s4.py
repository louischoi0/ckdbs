#!/usr/bin/env python3
"""PLAN-AC-001-S4, the close: what a WHERE normalised before its arm costs a
statement it does not touch (H6), and C01 and C02 for no loss.

Three arms: `base`, the engine before the milestone, `base2`, the same binary
again (the noise floor), and `new`.

    compile  a server an arm, all up at once, `cores = 1`, each on a P core of its
             own, the three CPUs rotated by round. A round runs `--k` statements of each shape
             on each arm, the arms rotated; the literals move and every statement
             is sent as text, so each is parsed and compiled. Kept: `compile_us` and `cpu_us` a
             call from `sys.statement_stats` (the parse, the names and the compile),
             the process's CPU, and the client's latencies. A shape of OUTSIDE holds
             an `OR`: H6 does not speak of it.
    oltpc    C01 (10 warehouses, 16 terminals) and C02 (1, 16) as
             `plan_ae_002_s5.py` cuts them: templates `mixed`, 2 s of ramp-up, 10 s measured, the log on
             tmpfs (`DEV-TMPFS`); C03 (10, 16, a pool of 256 MiB) and C04 (10, 1) by
             `--scenarios`. Over loaded volumes `--volumes`/w1-stats and
             w10-stats, every setting beside the driver's at its default

    plan_ac_001_s4.py --base BIN --new BIN --workdir D --out F.json --only compile|oltpc
                      [--oltpc BIN --volumes D] [--rounds N] [--k N] | --report F.json
"""
import argparse
import collections
import json
import os
import random
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
from plan_ae_001_arms import fetch  # noqa: E402

ARMS = ("base", "base2", "new")
ROWS = 20_000
CPUS = (1, 2, 3)
SHAPES = {
    "point": "SELECT id FROM t WHERE id = {a}",
    "range": "SELECT id FROM t WHERE id >= {a} AND id <= {b}",
    "index": "SELECT id FROM t WHERE v = {a} AND k = 7 AND n IS NOT NULL",
    "eight": "SELECT id FROM t WHERE id = {a} AND v >= 1 AND v <= 90000 AND k >= 0 AND k <= 99 "
             "AND n != 5 AND w > 0 AND w < 900000",
    "join": "SELECT t.id, u.w FROM t JOIN u ON t.v = u.id WHERE t.id = {a} AND u.w >= 0",
    "exists": "SELECT id FROM t WHERE id = {a} AND EXISTS (SELECT * FROM u WHERE u.id = t.v AND u.w >= 0)",
    "update": "UPDATE t SET w = {b} WHERE id = {a}",
}
OUTSIDE = {
    "list": "SELECT id FROM t WHERE v IN ({a}, {b})",
    "or": "SELECT id FROM t WHERE id = {a} AND (k = 7 OR w = 9)",
    "or-common": "SELECT id FROM t WHERE id = {a} AND ((k = 7 AND w = 9) OR (k = 7 AND w = 8))",
}
SCENARIOS = {"C01": (10, 16, 262144), "C02": (1, 16, 262144), "C03": (10, 16, 32768), "C04": (10, 1, 262144)}


def shape_stats(conn):
    """Sums over every shape but this view's own: calls, compile_us, timed_calls, cpu_us."""
    rows = fetch(conn, "SELECT kind, calls, compile_us, timed_calls, cpu_us, relations FROM sys.statement_stats")
    out = [0, 0, 0, 0]
    for r in rows:
        if (r[5] or "").startswith("public."):
            out = [x + int(y or 0) for x, y in zip(out, r[1:5])]
    return out


def compiles(args, out):
    servers = {}
    try:
        compile_rounds(args, out, servers)
    finally:
        for s in servers.values():
            s.stop()


def compile_rounds(args, out, servers):
    for i, arm in enumerate(ARMS):
        s1.PORT = 15681 + i
        servers[arm] = s1.Server(args.new if arm == "new" else args.base, None, f"{args.workdir}/c-{arm}", 1, 16384,
                                 "", new=False)
        c = servers[arm].conn
        c.execute("CREATE TABLE t (id int64 PRIMARY KEY, v int64, k int64, n int64 NULL, w int64) BTREE")
        c.execute("CREATE INDEX t_v ON t (v)")
        c.execute("CREATE TABLE u (id int64 PRIMARY KEY, w int64) BTREE")
        for at in range(1, ROWS + 1, 500):
            c.execute("INSERT INTO t VALUES " + ", ".join(f"({i}, {i}, {i % 100}, {i}, {i})" for i in range(at, at + 500)))
            c.execute("INSERT INTO u VALUES " + ", ".join(f"({i}, {i})" for i in range(at, at + 500)))
    os.sched_setaffinity(0, {5})
    shapes = {k: v for k, v in {**SHAPES, **OUTSIDE}.items() if not args.shapes or k in args.shapes.split(",")}
    for r in range(-1, args.rounds):  # round -1 warms and is not kept
        for i, arm in enumerate(ARMS):
            dk_close.pin(servers[arm].proc.pid, CPUS[(i + r) % 3])
        for at, (name, text) in enumerate(shapes.items()):
            turn = (r + at) % 3
            for arm in ARMS[turn:] + ARMS[:turn]:
                s, rng, was = servers[arm], random.Random(1000 * r + at), s1.host()
                before, cpu, lat = shape_stats(s.conn), dk_close.cpu_ns(s.proc.pid), []
                for _ in range(args.k):
                    a = rng.randint(1, ROWS - 10)
                    sql = text.format(a=a, b=a + 3)
                    t0 = time.perf_counter()
                    s.conn.drain(sql)
                    lat.append(time.perf_counter() - t0)
                cpu = dk_close.cpu_ns(s.proc.pid) - cpu
                calls, comp, timed, on = (y - x for x, y in zip(before, shape_stats(s.conn)))
                if r < 0:
                    continue
                if calls != args.k:
                    raise SystemExit(f"{name} {arm}: {calls} calls counted, {args.k} sent")
                out.append({"part": "compile", "round": r, "config": name, "arm": arm, "kind": "in H6" if name in SHAPES else "outside",
                            "host": was, "compile_us": comp / calls, "cpu_us": on / max(timed, 1),
                            "process_cpu_us": cpu / 1e3 / calls, "lat": {"stmt": s1.dist(lat)}})
        if out:
            s1.save(args, out)


def oltpc(args, out):
    for r in range(args.rounds):
        for name in args.scenarios.split(","):
            w, terminals, frames = SCENARIOS[name]
            for arm in ARMS[r % 3:] + ARMS[:r % 3]:
                was = s1.host()
                s = s1.Server(args.new if arm == "new" else args.base, f"{args.volumes}/w{w}-stats", f"{args.workdir}/run",
                              4, frames, s1.C02, new=False)
                sampled = r == args.rounds - 1
                if sampled:
                    s.conn.execute("SET ASH INTERVAL_MS 100")
                waits, cpu = s1.waits(s.conn), dk_close.cpu_ns(s.proc.pid)
                subprocess.run(["taskset", "-c", "4-7", args.oltpc, "run", "--engine", "kds", "--conn",
                                f"127.0.0.1:{s1.PORT}", "--warehouses", str(w), "--terminals", str(terminals),
                                "--rampup", "2", "--measure", "10", "--seed", str(r + 1), "--templates", "mixed",
                                "--out", f"{args.workdir}/run.json"], check=True, stdout=subprocess.DEVNULL)
                d = json.load(open(f"{args.workdir}/run.json"))
                cpu, tps = dk_close.cpu_ns(s.proc.pid) - cpu, d["throughput"]["tpm"] / 60
                row = {"part": "oltpc", "round": r, "config": name, "arm": arm, "kind": "mix", "host": was, "tps": tps,
                       "nopm": d["throughput"]["nopm"], "failed": d["failed"], "cpu_us_op": cpu / 1e3 / (tps * 12),
                       "lat": {t: {"n": v["commits"], **{k[:-3]: x * 1000 for k, x in v.items()
                                                         if k[0] == "p" and k.endswith("_ms")}}
                               for t, v in d["tx"].items()}}
                if sampled:
                    row["waits"] = {"/".join(map(str, k)): [v[0] - waits.get(k, (0, 0))[0], v[1] - waits.get(k, (0, 0))[1]]
                                    for k, v in s1.waits(s.conn).items() if v != waits.get(k)}
                    ash = fetch(s.conn, "SELECT state, event, class FROM sys.ash")
                    row["ash"] = dict(collections.Counter("/".join(map(str, x)) for x in ash).most_common(12))
                out.append(row)
                s1.save(args, out)
                s.stop()


def worse(new, old, sign, n=40000):
    """One-sided: how often a permutation of the rounds is as bad for `new`."""
    rng, both, at = random.Random(1), new + old, len(new)
    seen = sign * (statistics.mean(new) - statistics.mean(old))
    hits = 0
    for _ in range(n):
        rng.shuffle(both)
        hits += sign * (statistics.mean(both[:at]) - statistics.mean(both[at:])) >= seen - 1e-9
    return hits / n


def report(path):
    rows = json.load(open(path))
    for config in dict.fromkeys(r["config"] for r in rows):
        mine = [r for r in rows if r["config"] == config]
        keys = {k: (lambda r, k=k: r[k]) for k in ("tps", "compile_us", "cpu_us", "process_cpu_us", "cpu_us_op") if k in mine[0]}
        for what in mine[0]["lat"]:
            for p in [k for k in mine[0]["lat"][what] if k[0] == "p"]:
                keys[f"{what} {p}"] = lambda r, w=what, p=p: r["lat"][w][p]
        for name, f in keys.items():
            by = {arm: [f(r) for r in mine if r["arm"] == arm] for arm in ARMS}
            old, sign = by["base"] + by["base2"], -1 if name == "tps" else 1
            m = {a: statistics.mean(x) for a, x in by.items()}
            was = statistics.mean(old)
            beyond = m["new"] > max(old) if sign > 0 else m["new"] < min(old)
            print(f"{config:9} {name:22} base {m['base']:10,.2f}  base2 {m['base2']:10,.2f} [{min(old):,.2f}-{max(old):,.2f}]"
                  f"  new {m['new']:10,.2f} [{min(by['new']):,.2f}-{max(by['new']):,.2f}]"
                  f"  {100 * (m['new'] / was - 1):+.1f} %  p worse {worse(by['new'], old, sign):.4f}"
                  + ("  OUTSIDE THE SPREAD" if beyond else ""))
    for r in rows:
        if "ash" in r:
            top = sorted(r["waits"].items(), key=lambda kv: -kv[1][1])[:8]
            print(r["config"], r["arm"], "failed", r["failed"], "waits s", {k: round(v[1] / 1e6, 2) for k, v in top}, "ash", r["ash"])


def main():
    p = argparse.ArgumentParser()
    for a in ("base", "new", "oltpc", "volumes", "workdir", "out", "report", "only"):
        p.add_argument("--" + a)
    p.add_argument("--rounds", type=int, default=6)
    p.add_argument("--k", type=int, default=4000)
    p.add_argument("--shapes", help="compile: these alone; `update` wants --workdir on tmpfs, its log being a cost")
    p.add_argument("--scenarios", default="C01,C02")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    os.makedirs(args.workdir, exist_ok=True)
    {"compile": compiles, "oltpc": oltpc}[args.only](args, [])


if __name__ == "__main__":
    main()
