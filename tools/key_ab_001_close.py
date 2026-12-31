#!/usr/bin/env python3
"""KEY-AB-001's close: its opening commit (`A`, superblock 44) against its closing one (`B`, 45).

`A2` is `A`'s binary again, the noise floor. The two formats differ, so each engine loads its own volumes. The log is on
tmpfs (`DEV-TMPFS`): the milestone's cost is CPU alone, and it shows where CPU binds.

    keys     `cores = 1` and `--sessions` sessions with no pause, on named statements: a point read, a range of 100 rows,
             an update and an insert by the key, and a point read sent as text. A load is one server process, over three
             btrees of `--rows` rows: `int` (id int64), and `emb` and `bnd` (a int32, b int16), `bnd` bounded to BITS 31 and
             BITS 15 on `B` and declared as `emb` is on `A`. The two change places by round, on every arm alike.
    lines    H5: the pages ANALYZE counts for one order's lines, the same rows under a hand-packed int64 key and under
             (w, d, o, n), which `A` scatters by a hash and `B` bounds. A count, no timing.
    oltpc    the archive's C01 and C02 cut to 2 s of ramp-up and `--measure` seconds, `cores = 4`, templates `mixed`.

The arms of a round are rotated. The last round is read under ASH at 10 Hz and is reported apart, never averaged in.

    key_ab_001_close.py --a BIN --b BIN --oltpc BIN --workdir D --out F.json --only keys|lines|oltpc [--rounds N]
    key_ab_001_close.py --report F.json
"""
import argparse
import collections
import contextlib
import json
import multiprocessing
import os
import random
import re
import statistics
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import kwp  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
from plan_ae_001_arms import fetch  # noqa: E402

ARMS = ("A", "A2", "B")
TABLES = ("int", "emb", "bnd")
KINDS = ("read", "text", "range", "update", "insert")
WHERE = {"int": ("id = ?", "id >= ? AND id <= ?"), "emb": ("a = ? AND b = ?", "a = ? AND b >= ? AND b <= ?")}
WHERE["bnd"] = WHERE["emb"]
SCENARIOS = {"C01": 10, "C02": 1}
# A cadence run would fall at one moment of every load, so on one cell, and be read as that cell's cost.
NO_CHECKPOINT = "checkpoint_interval_ms = 600000\n"


def save(args, out):
    with open(args.out, "w") as f:
        json.dump(out, f, indent=1)
    with open(args.workdir + "/beat.txt", "w") as f:
        f.write(f"{time.time()} {len(out)} {out[-1]['config']} {out[-1]['arm']}\n")


def key(table, i):
    return (i,) if table == "int" else (i // 1000, i % 1000)


def binary(args, arm):
    return args.b if arm == "B" else args.a


@contextlib.contextmanager
def server(args, arm, base, cores, frames, extra=""):
    s = s1.Server(binary(args, arm), base, f"{args.workdir}/run", cores, frames, extra, new=False)
    try:
        yield s
    finally:
        s.stop()


def ddl(name, columns, pk):
    return f"CREATE TABLE {name} ({columns}, PRIMARY KEY ({pk})) BTREE"


def fill(conn, table, rows):
    for at in range(0, len(rows), 500):
        conn.execute(f"INSERT INTO {table} VALUES " + ",".join("(" + ",".join(map(str, r)) + ")" for r in rows[at:at + 500]))


def make(args, arm, name, build):
    """A volume of `arm`'s own format, made once and stopped cleanly."""
    base = f"{args.workdir}/{name}-{'B' if arm == 'B' else 'A'}"
    if not os.path.exists(base + ".done"):
        s = s1.Server(binary(args, arm), None, base, 4, 262144, new=False)
        try:
            build(s.conn, arm)
        finally:
            s.stop(keep=True)
        open(base + ".done", "w").close()
    return base


def key_tables(args):
    def build(conn, arm):
        for t in TABLES:
            columns, pk = ("id int64", "id") if t == "int" else ("a int32, b int16", "a, b")
            if t == "bnd" and arm == "B":
                pk = "a BITS 31, b BITS 15"
            conn.execute(ddl("t_" + t, columns + ", v int64, w int64", pk))
            fill(conn, "t_" + t, [(*key(t, i), i, 0) for i in range(1000, args.rows + 1000)])
    return build


def statements(table):
    t, (point, span) = "t_" + table, WHERE[table]
    marks = ", ".join("?" * (len(key(table, 0)) + 2))
    return {"read": f"SELECT v, w FROM {t} WHERE {point}", "range": f"SELECT v, w FROM {t} WHERE {span}",
            "update": f"UPDATE {t} SET w = w + 1 WHERE {point}", "insert": f"INSERT INTO {t} VALUES ({marks})"}


def bind(name, values, types):
    w = kwp._Writer().s("q").s(name).u16(len(values))
    for v, (oid, code) in zip(values, types):
        raw = struct.pack(code, v)
        w.u32(oid).u32(0).u32(len(raw)).raw(raw)
    return (kwp.frame(kwp.C_BIND, w.take()) + kwp.frame(kwp.C_EXECUTE, kwp._Writer().s("q").u32(0).take())
            + kwp.frame(kwp.C_CLOSE, kwp._Writer().u8(2).s("q").take()) + kwp.frame(kwp.C_SYNC))


def answer(conn, want):
    """Reads to S_READY and ends the run on a refusal or another count of rows."""
    rows = affected = 0
    while True:
        kind, _, payload = conn._recv_frame()
        if kind == kwp.S_ROW_BATCH:
            rows += int.from_bytes(payload[:2], "little")
        elif kind == kwp.S_COMPLETE:
            r = kwp._Reader(payload)
            r.text()
            affected = r.u64()
        elif kind == kwp.S_ERROR:
            raise SystemExit(f"refused: {conn._error(payload)}")
        elif kind == kwp.S_READY:
            if want not in (rows, affected):
                raise SystemExit(f"{rows} rows, {affected} affected, wanted {want}")
            return


def session(table, kind, k, cpu, rows, seconds, gate, pipe):
    os.sched_setaffinity(0, {cpu})
    rng, conn = random.Random(k), kwp.Connection("127.0.0.1", s1.PORT, timeout=60)
    own = [(kwp.T_INT64, "<q")] if table == "int" else [(kwp.T_INT32, "<i"), (kwp.T_INT16, "<h")]
    for name, sql in statements(table).items():
        conn.prepare(name, sql)
    fresh = 10_000_000 + k * 5_000_000

    def message():
        nonlocal fresh
        i = rng.randrange(1000, rows + 1000)
        if kind == "text":
            sql = statements(table)["read"].replace("?", "{}").format(*key(table, i))
            return kwp.frame(kwp.C_PARSE, kwp._Writer().s("").text(sql).take()) + kwp._QUERY_TAIL
        if kind == "range":
            i = i // 1000 * 1000 + i % 900
            first, last = key(table, i), key(table, i + 99)
            return bind(kind, (*first, last[-1]), own + own[-1:])
        if kind == "insert":
            fresh += 1
            return bind(kind, (*key(table, fresh), i, 0), own + [(kwp.T_INT64, "<q")] * 2)
        return bind(kind, key(table, i), own)

    lats = []
    gate.wait()
    start = time.perf_counter()
    while True:
        sent = message()
        at = time.perf_counter()
        if at - start >= seconds:
            break
        conn.sock.sendall(sent)
        answer(conn, 100 if kind == "range" else 1)
        lats.append(time.perf_counter() - at)
    pipe.send((time.perf_counter() - start, lats))
    conn.close()


def cpu0():
    """The server's CPU: its time so far, and the part of it not idle."""
    at = [int(x) for x in open("/proc/stat").read().split("cpu0 ")[1].split("\n")[0].split()[:8]]
    return sum(at), sum(at) - at[3] - at[4]


def cell(s, table, kind, args):
    ctx = multiprocessing.get_context("fork")
    gate, kids = ctx.Barrier(args.sessions + 1), []
    for k in range(args.sessions):
        here, there = ctx.Pipe(False)
        p = ctx.Process(target=session, args=(table, kind, k, 8 + k % 16, args.rows, args.cell_s, gate, there), daemon=True)
        p.start()
        there.close()
        kids.append((p, here))
    gate.wait(60)
    cpu = dk_close.cpu_ns(s.proc.pid)
    time.sleep(args.cell_s / 4)  # the sessions' own window, its ends left out
    was = cpu0()
    time.sleep(args.cell_s / 2)
    now = cpu0()
    got = [here.recv() for _, here in kids]
    cpu = dk_close.cpu_ns(s.proc.pid) - cpu
    for p, _ in kids:
        p.join()
    lats = [x for _, xs in got for x in xs]
    n = len(lats)
    wall = statistics.mean(g[0] for g in got)
    return {"tps": n / wall, "cpu_us_op": cpu / 1e3 / n, "busy": cpu / 1e9 / wall,
            "busy_cpu": (now[1] - was[1]) / (now[0] - was[0]),
            "lat": {kind: s1.dist(lats)}}


def turned(r):
    return ARMS[r % 3:] + ARMS[:r % 3]


def ash(conn):
    return collections.Counter("/".join(map(str, x)) for x in fetch(conn, "SELECT core, state, event, class FROM sys.ash"))


def sampled(conn, was=None):
    """Begins a sampled window, or ends it: the waits and the samples since `was`."""
    if was is None:
        conn.execute("SET ASH INTERVAL_MS 100")
        return s1.waits(conn), ash(conn)
    samples, by_core = collections.Counter(), collections.defaultdict(collections.Counter)
    for k, n in (ash(conn) - was[1]).items():
        core, _, what = k.partition("/")
        samples[what] += n
        by_core[core][what] += n
    return {"waits": {"/".join(map(str, k)): [v[0] - was[0].get(k, (0, 0))[0], v[1] - was[0].get(k, (0, 0))[1]]
                      for k, v in s1.waits(conn).items() if v != was[0].get(k)},
            "samples": samples.total(), "ash": dict(samples.most_common(12)),
            "ash_by_core": {c: dict(x.most_common(4)) for c, x in sorted(by_core.items())}}


def keys(args, out):
    bases = {arm: make(args, arm, "keys", key_tables(args)) for arm in ARMS}
    for r in range(args.rounds + 1):
        for arm in turned(r):
            was, last = s1.host(), r == args.rounds
            with server(args, arm, bases[arm], 1, 131072, NO_CHECKPOINT) as s:
                for table in ("int", "emb", "bnd") if r % 2 else ("int", "bnd", "emb"):
                    before = sampled(s.conn) if last else None
                    out += [{"part": "keys", "round": r, "sampled": last, "arm": arm, "config": f"{table} {kind}", "host": was,
                             **cell(s, table, kind, args)} for kind in KINDS]
                    if last:
                        out.append({"part": "waits", "arm": arm, "config": f"{table}, all five", **sampled(s.conn, before)})
                    save(args, out)


REST = "i_id int64, supply_w int64, quantity int64, amount int64, delivery int64, dist char(24)"
LINES = {"packed, key only": ("k int64", "k"), "packed, as the archive": ("k int64, o_id int64, number int64", "k"),
         "packed, as wide as by columns": ("k int64, w int32, d int32, o int64, n int32", "k"),
         "by columns": ("w int32, d int32, o int64, n int32", None)}


def lines(args, out):
    """10 districts of 600 orders of 5 to 15 lines, the districts' orders arriving in turn, as a client's do."""
    rng = random.Random(1)
    counts = {(d, o): rng.randint(5, 15) for o in range(1, 601) for d in range(1, 11)}
    packed = lambda d, o, n: ((10 + d) * 10_000_000 + o) * 100 + n
    rest = (7, 1, 5, 4200, 0, "'" + "d" * 24 + "'")

    def build(conn, arm):
        for t, (columns, pk) in enumerate(LINES.values()):
            pk = pk or ("w BITS 12, d BITS 4, o BITS 26, n BITS 6" if arm == "B" else "w, d, o, n")
            conn.execute(ddl(f"l{t}", f"{columns}, {REST}", pk))
            fill(conn, f"l{t}", [((packed(d, o, n),), (packed(d, o, n), o, n), (packed(d, o, n), 1, d, o, n), (1, d, o, n))[t] + rest
                                 for (d, o), c in counts.items() for n in range(1, c + 1)])
    for arm in ("A", "B"):
        with server(args, arm, make(args, arm, "lines", build), 1, 65536) as s:
            for t, shape in enumerate(LINES):
                pages, rows = [], 0
                for (d, o), c in counts.items():
                    where = f"w = 1 AND d = {d} AND o = {o}" if t == 3 else f"k >= {packed(d, o, 0)} AND k <= {packed(d, o, 99)}"
                    sql = f"SELECT i_id, quantity, amount FROM l{t} WHERE {where}"
                    text = " ".join(" ".join(map(str, r)) for r in fetch(s.conn, "ANALYZE " + sql))
                    pages.append(int(re.findall(r"\bpages=(\d+)", text)[-1]))
                    got = len(fetch(s.conn, sql))
                    if got != c:
                        raise SystemExit(f"{got} lines, wanted {c}: {sql}")
                    rows += got
                leaves = str(fetch(s.conn, f"SELECT leaves FROM sys.relation_stats WHERE name = 'l{t}'")[0][0])
                out.append({"part": "lines", "arm": arm, "config": shape, "orders": len(pages), "rows": rows, "leaves": leaves,
                            "mean": statistics.mean(pages), "min": min(pages), "max": max(pages),
                            "pages": dict(collections.Counter(pages)), "sample": text[-1500:]})
                save(args, out)


def oltpc(args, out):
    conn = f"127.0.0.1:{s1.PORT}"

    def loader(w):
        return lambda *_: subprocess.run([args.oltpc, "load", "--engine", "kds", "--conn", conn, "--warehouses", str(w),
                                          "--threads", "4", "--seed", "1", "--out", f"{args.workdir}/load.json"],
                                         check=True, stdout=subprocess.DEVNULL)
    chosen = {c: SCENARIOS[c] for c in args.scenarios.split(",")}
    bases = {(c, arm): make(args, arm, c, loader(w)) for c, w in chosen.items() for arm in ARMS}
    for r in range(args.rounds + 1):
        for c, w in chosen.items():
            for arm in turned(r):
                was = s1.host()
                with server(args, arm, bases[c, arm], 4, 262144, s1.C02) as s:
                    before = sampled(s.conn) if r == args.rounds else None
                    cpu = dk_close.cpu_ns(s.proc.pid)
                    subprocess.run(["taskset", "-c", "4-7", args.oltpc, "run", "--engine", "kds", "--conn", conn,
                                    "--warehouses", str(w), "--terminals", "16", "--rampup", "2", "--measure",
                                    str(args.measure), "--seed", str(r + 1), "--templates", args.templates, "--out",
                                    f"{args.workdir}/run.json"], check=True, stdout=subprocess.DEVNULL)
                    cpu, d = dk_close.cpu_ns(s.proc.pid) - cpu, json.load(open(f"{args.workdir}/run.json"))
                    tps = d["throughput"]["tpm"] / 60
                    out.append({"part": "oltpc", "round": r, "sampled": before is not None, "config": c, "arm": arm, "host": was,
                                "tps": tps, "failed": d["failed"], "cpu_us_op": cpu / 1e3 / (tps * (args.measure + 2)),
                                "lat": {t: {"n": v["commits"], "p50": v["p50_ms"] * 1e3, "p99": v["p99_ms"] * 1e3}
                                        for t, v in d["tx"].items()}})
                    if before is not None:
                        out.append({"part": "waits", "arm": arm, "config": c, "ops": tps * (args.measure + 2),
                                    **sampled(s.conn, before)})
                    save(args, out)


def worse(base, new, up):
    """One-sided permutation of the loads: the share of 20,000 draws whose means differ by as much, `new` worse."""
    rng, both, k = random.Random(1), base + new, len(new)
    sign = -1 if up else 1
    gap = lambda xs: sign * (statistics.mean(xs[-k:]) - statistics.mean(xs[:-k]))
    seen, hits = gap(both), 0
    for _ in range(20000):
        rng.shuffle(both)
        hits += gap(both) >= seen - 1e-12
    return hits / 20000


def compare(rows, name, judge):
    """`B` against the `A` and `A2` loads together, the sampled round left out and printed beside."""
    timed = [r for r in rows if not r["sampled"]]
    base, new = [r for r in timed if r["arm"] != "B"], [r for r in timed if r["arm"] == "B"]
    mid = lambda key: " ".join(f"{a} {statistics.median(r[key] for r in timed if r['arm'] == a):.2f}" if key in timed[0] else "-"
                               for a in ARMS)
    print(f"\n{name}   loads {len(base)} + {len(new)}, cpu us/op {mid('cpu_us_op')}, busy {mid('busy')}, busy_cpu {mid('busy_cpu')}, "
          f"failed {sum(r.get('failed', 0) for r in rows)}, sampled round tps "
          + " ".join(f"{r['arm']} {r['tps']:,.0f}" for r in rows if r["sampled"]))
    measures = {"tps": lambda r: r["tps"]}
    for kind in base[0]["lat"]:
        for p in ("p50", "p99"):
            if kind.lower() != "delivery":
                measures[f"{kind} {p} us"] = lambda r, kind=kind, p=p: r["lat"][kind][p]
    for m, f in measures.items():
        x, y, up = [f(r) for r in base], [f(r) for r in new], m == "tps"
        a, a2, b = (statistics.median(f(r) for r in timed if r["arm"] == arm) for arm in ARMS)
        p = worse(x, y, up)
        print(f"  {m:22} A {a:11,.1f}  A2 {a2:11,.1f}  B {b:11,.1f}  {100 * (b / statistics.median(x) - 1):+6.2f} %"
              f"  A's spread {min(x):,.1f} to {max(x):,.1f}  p {p:.4f}{judge(b, x, up, p)}")


def outside(b, x, up, p):
    return "  OUTSIDE" if (b < min(x) if up else b > max(x)) else "  stated cost" if p < 0.01 else ""


def loss(b, x, up, p):
    return "  LOSS" if p < (0.05 if up else 0.01) else ""


def report(path):
    rows = json.load(open(path))
    for r in rows:
        if r["part"] == "lines":
            print({k: r[k] for k in ("arm", "config", "orders", "rows", "leaves", "mean", "min", "max")})
    for part, judge in (("keys", outside), ("oltpc", loss)):
        for config in dict.fromkeys(r["config"] for r in rows if r["part"] == part):
            compare([r for r in rows if r["part"] == part and r["config"] == config], config, judge)
    for r in rows:
        if r["part"] == "waits":
            print("\nwaits", r["arm"], r["config"], "samples", r["samples"],
                  [(e, round(100 * n / r["samples"], 1)) for e, n in list(r["ash"].items())[:5]])
            print("  ", sorted(((k, *v) for k, v in r["waits"].items()), key=lambda x: -x[2])[:7])


def main():
    p = argparse.ArgumentParser()
    for a in ("a", "b", "oltpc", "workdir", "out", "only", "report"):
        p.add_argument("--" + a)
    for a, d in (("rounds", 12), ("rows", 200_000), ("sessions", 16), ("cell-s", 2), ("measure", 10)):
        p.add_argument("--" + a, type=int, default=d)
    p.add_argument("--templates", default="mixed")
    p.add_argument("--scenarios", default="C01,C02")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    os.makedirs(args.workdir, exist_ok=True)
    out = []
    {"keys": keys, "lines": lines, "oltpc": oltpc}[args.only](args, out)


if __name__ == "__main__":
    main()
