#!/usr/bin/env python3
"""PLAN-AD-001-S3: where the index union (`kIndexUnion`) wins over the walk it
stands for, what sets its cap, and what a decline costs (H2, H3, Q3, Q5).

Every statement is asked as written and as its own walk (`PLAN STRICT (ACCESS t
SCAN)`), interleaved, on one server. Two binaries: `new`, the engine, and `free`,
the same source with `kMaxUnionReads` at 1 << 20, whose union never declines on
size: the crossover is read on it. `w` and `x` hold scattered permutations of
1..rows, so the two branches name rows all over the relation.

    grid     union against walk over the keys matched, by relation, in the pool
             and past it (a pool of 4 to 8 MiB, the file in the
             page cache: `pool`; and dropped from it before each statement: `device`)
    narrow   H2: an OR of narrow branches beside each branch alone
    decline  H3: `new`, a collection past the cap beside its walk
    limit    Q5: `new`, `LIMIT 1` on common and on rare values
    write    `new`, an UPDATE by the union beside its walk
    beside   a session of point reads on the one core while another runs cold unions
             or their walks: the neighbour's latency

The log is on tmpfs, the data file under --workdir (`DEV-TMPFS`).

    plan_ad_001_s3.py --new BIN --free BIN --workdir D --out F.json [--only a,b]
                      [--reps N] [--small] | --report F.json
"""
import argparse
import json
import multiprocessing
import os
import random
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import plan_ae_002_s1 as s1  # noqa: E402
from plan_ae_001_arms import analyze  # noqa: E402
from plan_ae_001_s1 import Client  # noqa: E402

PORT = 15721
WAL = f"/dev/shm/plan-ad-001-{os.getpid()}"
LOAD_FRAMES = 65536
# name: rows, pad bytes, pool frames of a run past it
RELATIONS = {"20k": (20_000, 0, None), "200k": (200_000, 0, 512), "200k-wide": (200_000, 200, 1024),
             "1M": (1_000_000, 0, 1024)}
KEYS = (250, 500, 1000, 2000, 4000, 8000, 16000, 32000, 64000, 128000)
SCAN = " PLAN STRICT (ACCESS t SCAN)"


class Volume:
    """One loaded relation; `up` mounts it under a binary and a pool."""

    def __init__(self, args, name):
        self.rows, self.pad, self.past = RELATIONS[name]
        self.dir, self.proc = f"{args.workdir}/{name}", None
        shutil.rmtree(self.dir, ignore_errors=True)
        os.makedirs(self.dir)
        self.wal = f"{WAL}/{name}"
        c = self.up(args.new, LOAD_FRAMES)
        n = self.rows
        c.execute("CREATE TABLE t (id int64 PRIMARY KEY, v int64, w int64, x int64, n int64"
                  + (f", pad char({self.pad})" if self.pad else "") + ") BTREE")
        for col in "vwx":
            c.execute(f"CREATE INDEX t_{col} ON t ({col})")
        tail = f", '{'p' * self.pad}'" if self.pad else ""
        for at in range(1, n + 1, 500):
            c.execute("INSERT INTO t VALUES " + ", ".join(
                f"({i}, {i}, {i * 7919 % n + 1}, {i * 104729 % n + 1}, 0{tail})" for i in range(at, at + 500)))

    def up(self, binary, frames):
        self.down()
        with open(f"{self.dir}/kds.conf", "w") as f:
            f.write(f"data_file = {self.dir}/kds.db\nwal_dir = {self.wal}\nlog_dir = {self.dir}\nlog_file = kds.log\n"
                    f"listen_address = 127.0.0.1\nport = {PORT}\nbuffer_pool_frames = {frames}\n"
                    "durability = group\ncores = 1\nreactor_cpus = 1\nstatistics_update = manual\n")
        self.proc = subprocess.Popen(["taskset", "-c", "1", binary, "--config", f"{self.dir}/kds.conf"],
                                     stdout=open(f"{self.dir}/out.log", "w"), stderr=subprocess.STDOUT)
        end = time.time() + 60
        while True:
            try:
                self.conn = Client(PORT)
                return self.conn
            except OSError:
                if time.time() > end or self.proc.poll() is not None:
                    raise SystemExit("no server: " + open(f"{self.dir}/out.log").read()[-2000:])
                time.sleep(0.05)

    def down(self):
        if self.proc is not None:
            self.conn.close()
            self.proc.terminate()
            self.proc.wait(120)
            self.proc = None

    def forget(self):
        """The data file's clean pages leave the page cache; no root is needed."""
        fd = os.open(f"{self.dir}/kds.db", os.O_RDONLY)
        os.fdatasync(fd)
        os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
        os.close(fd)


def windows(rng, rows, keys):
    """Two independently placed windows of keys/2 values, one on each scattered column
    (an arithmetic progression of ids each: evenly spread, not random)."""
    half = max(1, min(keys, rows) // 2)
    a, b = rng.randint(1, rows - half + 1), rng.randint(1, rows - half + 1)
    return f"w BETWEEN {a} AND {a + half - 1} OR x BETWEEN {b} AND {b + half - 1}"


def one(conn, sql):
    at = time.perf_counter()
    n = conn.drain(sql)
    return (time.perf_counter() - at) * 1e6, n


def pair(vol, sqls, reps, cold=False, same_rows=True):
    """`sqls`: makes the statements' forms of one repetition. Interleaved, the
    order turned each repetition. `same_rows`: the forms' row counts must agree (an UPDATE
    counts none)."""
    took = {}
    for r in range(-1, reps):
        forms = list(sqls().items())
        turn = r % len(forms)
        counts = set()
        for name, sql in forms[turn:] + forms[:turn]:
            if cold:
                vol.forget()
            us, n = one(vol.conn, sql)
            counts.add(n)
            if r >= 0:
                took.setdefault(name, []).append(us)
        if same_rows and len(counts) != 1:
            raise SystemExit(f"rows differ: {forms}: {counts}")
    return {k: s1.dist([u / 1e6 for u in v]) for k, v in took.items()}, max(counts)


def note(conn, sql):
    """The step line `ANALYZE` counts, and each branch's."""
    return [x.strip() for x in "\n".join(analyze(conn, sql)).replace("\\n", "\n").split("\n")
            if ("opens=" in x or "reads=" in x) and not x.startswith("analyze")]


def grid(args, vol, name, add):
    states = [("in", LOAD_FRAMES)] + ([("pool", vol.past), ("device", vol.past)] if vol.past else [])
    for state, frames in states:
        vol.up(args.free, frames)
        reps = args.reps if state != "device" else max(3, args.reps // 2)
        for keys in KEYS:
            if keys > vol.rows * 0.4 or (state == "device" and keys > 16000):
                continue
            rng = random.Random(keys)

            def sqls():
                q = "SELECT id FROM t WHERE " + windows(rng, vol.rows, keys)
                return {"union": q, "walk": q + SCAN}
            lat, rows = pair(vol, sqls, reps, state == "device")
            add("grid", f"{name} {state}", keys, lat, rows, note(vol.conn, sqls()["union"]))


def narrow(args, vol, name, add):
    vol.up(args.new, LOAD_FRAMES)
    rng = random.Random(5)
    shapes = {"v = OR id =": ("v = {a}", "id = {b}"), "w = OR x =": ("w = {a}", "x = {b}"),
              "list OR id =": ("v IN ({a}, {b}, {c})", "id = {d}"),
              "11 of v OR 11 of id": ("v BETWEEN {a} AND {a10}", "id BETWEEN {b} AND {b10}"),
              "two conjuncts OR id =": ("(v = {a} AND n = 0)", "id = {b}")}
    for shape, branches in shapes.items():
        def sqls():
            v = {k: rng.randint(1, vol.rows - 20) for k in "abcd"}
            v.update(a10=v["a"] + 10, b10=v["b"] + 10)
            b = [x.format(**v) for x in branches]
            return {"union": "SELECT id FROM t WHERE " + " OR ".join(b),
                    "branch 1": "SELECT id FROM t WHERE " + b[0], "branch 2": "SELECT id FROM t WHERE " + b[1]}
        lat, rows = pair(vol, sqls, args.reps * 30, same_rows=False)
        add("narrow", name, shape, lat, rows, note(vol.conn, sqls()["union"]))


def decline(args, vol, name, add):
    vol.up(args.new, LOAD_FRAMES)
    rng = random.Random(6)
    n = vol.rows
    forms = {"just past, index": lambda: windows(rng, n, 4400),
             "a quarter of the rows": lambda: windows(rng, n, n // 4),
             "every row, index": lambda: f"w BETWEEN 1 AND {n} OR x = 5",
             "every row, key range": lambda: f"id BETWEEN 1 AND {n} OR x = 5",
             "last branch passes": lambda: f"x BETWEEN 1 AND 4000 OR w BETWEEN 1 AND {n // 2}"}
    for shape, where in forms.items():
        def sqls():
            q = "SELECT id FROM t WHERE " + where()
            return {"union": q, "walk": q + SCAN}
        lat, rows = pair(vol, sqls, args.reps * 3)
        add("decline", name, shape, lat, rows, note(vol.conn, sqls()["union"]))


def limit(args, vol, name, add):
    vol.up(args.new, LOAD_FRAMES)
    n = vol.rows
    forms = {"common, collected": "w BETWEEN 1 AND 2000 OR x BETWEEN 1 AND 2000",
             "common, declined": f"w BETWEEN 1 AND {n // 2} OR x = 5",
             "rare, row at the end": f"v = {n - 1} OR v = {n - 2} OR id = {n}",
             "rare, no row": f"v = {n + 5} OR id = {n + 5}"}
    for shape, where in forms.items():
        def sqls():
            q = "SELECT id FROM t WHERE " + where + " LIMIT 1"
            return {"union": q, "walk": q + SCAN}
        lat, rows = pair(vol, sqls, args.reps * 5)
        add("limit", name, shape, lat, rows, note(vol.conn, sqls()["union"]))


def write(args, vol, name, add):
    vol.up(args.new, LOAD_FRAMES)
    rng = random.Random(7)
    for keys in (2, 500, 4000, 16000, 50000):
        def sqls():
            q = "UPDATE t SET n = n + 1 WHERE " + windows(rng, vol.rows, keys)
            return {"union": q, "walk": q + SCAN}
        if keys > vol.rows * 0.4:
            continue
        lat, rows = pair(vol, sqls, args.reps)
        add("write", name, keys, lat, rows, [])


def neighbour(gate, stop, pipe):
    os.sched_setaffinity(0, {6})
    conn, out, rng = Client(PORT), [], random.Random(3)
    gate.wait()
    while not stop.is_set():
        us, _ = one(conn, f"SELECT id FROM t WHERE id = {rng.randint(1, 100)}")
        out.append(us / 1e6)
    pipe.send(out)
    conn.close()


def beside(args, vol, name, add):
    ctx = multiprocessing.get_context("fork")
    for state in ("in", "device"):
        vol.up(args.new, LOAD_FRAMES if state == "in" else vol.past)
        for arm in ("alone", "union", "walk"):
            gate, stop, (here, there) = ctx.Barrier(2), ctx.Event(), ctx.Pipe(False)
            p = ctx.Process(target=neighbour, args=(gate, stop, there), daemon=True)
            p.start()
            rng, own = random.Random(8), []
            gate.wait(60)
            end = time.time() + args.seconds
            while time.time() < end:
                if arm == "alone":
                    time.sleep(0.05)
                    continue
                if state == "device":
                    vol.forget()
                q = "SELECT id FROM t WHERE " + windows(rng, vol.rows, 3900)
                own.append(one(vol.conn, q + (SCAN if arm == "walk" else ""))[0] / 1e6)
            stop.set()
            lats = here.recv()
            p.join()
            worst = round(max(lats) * 1e6, 1)
            add("beside", f"{name} {state}", arm, {"neighbour": {**s1.dist(lats), "max": worst},
                                                   **({"own": s1.dist(own)} if own else {})}, 0, [])


PARTS = {"grid": (grid, ("20k", "200k", "200k-wide", "1M")), "narrow": (narrow, ("200k",)),
         "decline": (decline, ("20k", "200k", "1M")), "limit": (limit, ("200k",)),
         "write": (write, ("200k",)), "beside": (beside, ("1M",))}


def report(path):
    for r in json.load(open(path)):
        lat = r["lat"]
        line = "  ".join(f"{k} {v['p50']:,.0f} [{v['p25']:,.0f} p99 {v['p99']:,.0f}"
                         + (f" max {v['max']:,.0f}" if "max" in v else "") + f"] n {v['n']}" for k, v in lat.items())
        ratio = f"  union/walk {lat['union']['p50'] / lat['walk']['p50']:.2f}" if "walk" in lat and "union" in lat else ""
        if "branch 1" in lat:
            ratio = f"  union/sum {lat['union']['p50'] / (lat['branch 1']['p50'] + lat['branch 2']['p50']):.2f}"
        print(f"{r['part']:8}{r['config']:18}{str(r['shape']):24} rows {r['rows']:<7} {line}{ratio}")
        if r["part"] in ("decline", "limit"):
            print("            " + " | ".join(r["note"][:1]))


def main():
    p = argparse.ArgumentParser()
    for a in ("new", "free", "workdir", "out", "report"):
        p.add_argument("--" + a)
    p.add_argument("--only", default=",".join(PARTS))
    p.add_argument("--reps", type=int, default=9)
    p.add_argument("--seconds", type=float, default=6)
    p.add_argument("--small", action="store_true", help="a tenth of the rows, to try the driver")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    if args.small:
        for k, (rows, pad, past) in RELATIONS.items():
            RELATIONS[k] = (rows // 10, pad, past)
    os.sched_setaffinity(0, {5})
    out, parts = [], args.only.split(",")

    def add(part, config, shape, lat, rows, lines):
        out.append({"part": part, "config": config, "shape": shape, "lat": lat, "rows": rows, "note": lines,
                    "host": s1.host(), "arm": "-", "kind": str(shape)})
        s1.save(args, out)
    os.makedirs(args.workdir, exist_ok=True)
    try:
        for name in RELATIONS:
            mine = [part for part in parts if name in PARTS[part][1]]
            if not mine:
                continue
            vol = Volume(args, name)
            try:
                for part in mine:
                    PARTS[part][0](args, vol, name, add)
            finally:
                vol.down()
                shutil.rmtree(vol.dir, ignore_errors=True)
    finally:
        shutil.rmtree(WAL, ignore_errors=True)


if __name__ == "__main__":
    main()
