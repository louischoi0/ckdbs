#!/usr/bin/env python3
"""IO-AF-001-S0's cells: what the pages a step has already named cost while the
step reads them one at a time. The server is as it is; nothing is built.

`instructions/v3.7.0/workorder-io-af-001-pages-a-step-names-read-ahead-of-it.md`
§6 (S0); the cells' reasons are `io-af-001-s0-census.md` §9.

Two relations of the same rows, `af_b` (btree) and `af_h` (heap), each four
times the small pool, with one non-unique index a grouping: `s<N>` puts N rows
under a value scattered over the relation, `c<N>` N rows whose tuple keys follow
one another. `af_o` is the join's outer relation and `af_hot` the never-miss
sessions' own, both small.

Shapes (`--shapes`), one session's statement each:

    b:s64 h:c8 ..  SELECT id, c0 FROM af_<b|h> WHERE <s|c><N> = v   (C1)
    b:in64         SELECT id, c0 FROM af_b WHERE id IN (<64 scattered keys>) (C2)
    b:join64       af_o's 64 rows of one group, each probing af_b by key (C3)
    b:up64         UPDATE af_b SET c0 = c0 + 1 WHERE s64 = v   (C4)

Cells. A cell is a mount, but `ask` runs inside `cold`'s:

    pool   the pool holds everything
    warm   the pool holds a quarter of a relation; the page cache the whole file
    cold   the same pool; the page cache is emptied of the file before each
           statement (`posix_fadvise(DONTNEED)`), outside the time taken
    ask    cold, and the client asks the kernel for the statement's row pages
           (`WILLNEED`, one call a page) and then sends it, **the asks inside the
           time taken**: a stand-in for a window as wide as the statement, with no
           bound on what is in flight. It is a hint at the room, not a forecast

Two slices a shape and cell: `closed`, statements back to back, whose figures
are the statement's; `open`, a statement every `--util`-th of what its rows' device
reads would fill, whose figure is the never-miss sessions' (`hot`: point reads
of resident keys on the same core, open-loop, timed from the due instant).
The write runs open only: back to back it dirties the small pool faster than the
writeback empties it and is refused (`buffer pool full`). `cold` and `ask`
share a mount, so each draws values of its own; the other cells draw `cold`'s.
A round is every mount once, the order of the mounts turned each round.

    tools/io_af_s0_premise.py --bin <copy of kds_server> --port P \\
        --workdir ~/bench-runs/io-af-001/s0 --out bench/<version>/archive/<name>
"""

import argparse
import json
import os
import random
import re
import shutil
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bb_overhead_benchmark import host_state, meta_all  # noqa: E402
from ba_census import data_device  # noqa: E402
from bl_mixed import connect_on, must, pct  # noqa: E402
from dt_s0_premise import (cached_fraction, drop_cache, probe_device, query,  # noqa: E402
                           start_server, stop_server, warm_cache)
from io_ae_s1_ceiling import ash_since, deltas, snapshot, wait_until  # noqa: E402

PAGE = 8192
GROUPS = (8, 64, 512)
HOT_ROWS = 500
SHAPES = [f"{t}:{o}{n}" for t in "bh" for o in "sc" for n in GROUPS] + \
    ["b:in8", "b:in64", "b:join64", "b:up64"]
OPEN_SHAPES = ["b:s8", "b:s64", "b:s512", "b:c64", "h:s64", "b:in64", "b:join64", "b:up64"]


def scattered(rows):
    """order[i]: the id at place i of a fixed shuffle; group v is places vN.."""
    order = list(range(1, rows + 1))
    random.Random(7).shuffle(order)
    return order


# ---- the relations ----------------------------------------------------------

def load(args, wd):
    proc, err, be, _pid, _log = start_server(args, wd, "load", 1, args.frames_all, False)
    cols = [f"{o}{n}" for o in "sc" for n in GROUPS]
    place = {id_: at for at, id_ in enumerate(scattered(args.rows))}
    pad = "x" * args.pad
    for table, kind in (("af_b", "BTREE"), ("af_h", "HEAP")):
        must(be, f"CREATE TABLE {table} (id int64 PRIMARY KEY, " +
             ", ".join(f"{c} int64" for c in cols) + f", c0 int64, pad char({args.pad})) {kind}")
        for at in range(1, args.rows + 1, 100):
            must(be, f"INSERT INTO {table} VALUES " + ", ".join(
                "(" + ", ".join(map(str, [i] + [place[i] // n for n in GROUPS] +
                                    [(i - 1) // n for n in GROUPS] + [i])) + f", '{pad}')"
                for i in range(at, min(at + 100, args.rows + 1))))
        for c in cols:
            must(be, f"CREATE INDEX {table}_{c} ON {table} ({c})")
    must(be, "CREATE TABLE af_o (id int64 PRIMARY KEY, g int64, ref int64) BTREE")
    order = scattered(args.rows)[::-1]  # not af_b's own groups
    n = args.outer_groups * 64
    for at in range(0, n, 100):
        must(be, "INSERT INTO af_o VALUES " + ", ".join(
            f"({i + 1}, {i // 64}, {order[i]})" for i in range(at, min(at + 100, n))))
    must(be, "CREATE INDEX af_o_g ON af_o (g)")
    must(be, "CREATE TABLE af_hot (id int64 PRIMARY KEY, c0 int64) BTREE")
    must(be, "INSERT INTO af_hot VALUES " + ", ".join(f"({i}, {i})" for i in range(1, HOT_ROWS + 1)))
    oids = {r["name"]: int(r["oid"]) for r in query(be, "SELECT name, oid FROM sys.tables")
            if r["name"].startswith("af_")}
    stop_server(proc, err, be)
    return oids


def page_of_rows(path, oid, rows):
    """id -> the page its row is on, read from the stopped server's file."""
    out = [0] * (rows + 1)
    with open(path, "rb") as f:
        page_id = 0
        while chunk := f.read(PAGE * 512):
            for at in range(0, len(chunk), PAGE):
                if chunk[at] in (3, 15) and struct.unpack_from("<Q", chunk, at + 24)[0] == oid:
                    for s in range(struct.unpack_from("<H", chunk, at + 34)[0]):
                        off, length, dead = struct.unpack_from("<HHB", chunk, at + 48 + 5 * s)
                        if length and not dead:
                            word = struct.unpack_from("<Q", chunk, at + off + 20)[0]
                            out[word & ((1 << 52) - 1)] = page_id
                page_id += 1
    return out


class Shape:
    """One statement shape: its text for a value drawn, and the rows it names."""

    def __init__(self, name, args, order):
        self.table, what = name.split(":")
        self.kind, self.n = re.fullmatch(r"([a-z]+)(\d+)", what).groups()
        self.n, self.args, self.order = int(self.n), args, order

    def draw(self, rng):
        """(sql, its row ids, rows expected)"""
        t, n, rows = f"af_{self.table}", self.n, self.args.rows
        if self.kind == "in":
            ids = rng.sample(range(1, rows + 1), n)
            return f"SELECT id, c0 FROM {t} WHERE id IN ({', '.join(map(str, ids))})", ids, n
        if self.kind == "join":
            g = rng.randrange(self.args.outer_groups)
            ids = self.order[::-1][g * 64:(g + 1) * 64]
            return (f"SELECT o.id, i.c0 FROM af_o AS o JOIN {t} AS i ON i.id = o.ref "
                    f"WHERE o.g = {g}"), ids, n
        g = rng.randrange(rows // n)
        if self.kind == "c":
            return (f"SELECT id, c0 FROM {t} WHERE c{n} = {g}",
                    list(range(g * n + 1, (g + 1) * n + 1)), n)
        ids = self.order[g * n:(g + 1) * n]
        if self.kind == "up":
            return f"UPDATE {t} SET c0 = c0 + 1 WHERE s{n} = {g}", ids, n
        return f"SELECT id, c0 FROM {t} WHERE s{n} = {g}", ids, n


# ---- one session, a slice at a time -----------------------------------------

def client(args):
    be = connect_on(args.port, 0)
    if args.role == "stmt":
        order = scattered(args.rows)
        shapes = {s: Shape(s, args, order) for s in args.shapes}
        with open(args.pages) as f:
            pages = json.load(f)
        fd = os.open(args.data, os.O_RDONLY)
    print("ready", flush=True)
    for line in sys.stdin:
        plan = json.loads(line)
        stop = plan["start"] + plan["seconds"]
        rng = random.Random(f"{plan['seed']}:{args.role}:{args.index}")
        out = {"lat": [], "late": [], "errors": 0, "first_error": None, "wrong": 0, "asked": 0,
               "unsent": 0, "prepare_s": 0.0}
        beside = args.role != "stmt"
        interval = 1.0 / args.hot_rate if beside else plan["interval"]
        phase = interval * args.index / max(1, args.hot) if beside else 0.0
        i = 0
        while True:
            due = plan["start"] + phase + i * interval if interval else 0.0
            now = time.time()
            if due >= stop or now >= stop:
                break
            if args.role == "hot":
                sql, ids, want = (f"SELECT id, c0 FROM af_hot WHERE id = {rng.randint(1, HOT_ROWS)}",
                                  (), 1)
            elif args.role == "park":  # S2's: a cold row by key, read off its core
                sql, ids, want = (f"SELECT id, c0 FROM af_b WHERE id = {rng.randint(1, args.rows)}",
                                  (), 1)
            else:
                sql, ids, want = shapes[plan["shape"]].draw(rng)
                if plan["cell"] in ("cold", "ask"):
                    os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
                    out["prepare_s"] += time.time() - now
            wait_until(max(due, plan["start"]))
            t0 = time.time()
            if plan["cell"] == "ask" and ids:
                for p in sorted({pages[plan["shape"][0]][k] for k in ids}):
                    os.posix_fadvise(fd, p * PAGE, PAGE, os.POSIX_FADV_WILLNEED)
                    out["asked"] += 1
            reply = be.conn.count(sql)  # rows counted, none rendered
            t1 = time.time()
            if reply.startswith("ERR"):
                out["errors"] += 1
                out["first_error"] = out["first_error"] or reply[:200]
            elif not reply.startswith(f"UPDATED {want}" if sql[0] == "U" else f"ROWS {want} "):
                out["wrong"] += 1
                out["first_error"] = out["first_error"] or reply[:120]
            out["lat"].append(t1 - t0)
            out["late"].append(t1 - (due or t0))
            i += 1
        while interval and plan["start"] + phase + i * interval < stop:
            out["unsent"] += 1
            i += 1
        print(json.dumps(out), flush=True)


# ---- one mount --------------------------------------------------------------

def run_mount(args, wd, rnd, cell, device_read_s, results):
    if cell == "cold":
        drop_cache(args.data)
    else:
        warm_cache(args.data)
    proc, err, ctl, pid, _log = start_server(
        args, wd, f"r{rnd}-{cell}", 1, args.frames_all if cell == "pool" else args.frames, False)
    clients = []
    try:
        for t in ("af_b", "af_h", "af_o", "af_hot"):  # the pool full, and its inner pages in it
            query(ctl, f"SELECT id FROM {t} WHERE id = 1")
            if cell == "pool" or t[3:] in ("o", "hot"):
                query(ctl, f"SELECT COUNT(id) FROM {t} WHERE c0 = -1" if t != "af_o" else
                      "SELECT COUNT(id) FROM af_o WHERE ref = -1")
        cpus = args.client_cpus.split(",")
        for n, (role, index) in enumerate([("stmt", 0)] + [("hot", i) for i in range(args.hot)]):
            clients.append((role, subprocess.Popen(
                ["taskset", "-c", cpus[n], sys.executable, os.path.abspath(__file__), "--client",
                 "--role", role, "--index", str(index), "--port", str(args.port),
                 "--rows", str(args.rows), "--data", args.data, "--shapes", ",".join(args.shapes),
                 "--pages", os.path.join(args.workdir, "pages.json"), "--hot", str(args.hot),
                 "--hot-rate", str(args.hot_rate), "--outer-groups", str(args.outer_groups)],
                stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)))
        for role, p in clients:
            if p.stdout.readline() != "ready\n":
                raise SystemExit(f"{role} did not connect")
        last = rnd == args.rounds
        if last:
            must(ctl, "SET ASH INTERVAL_MS 100")  # bench/README.md: the last run's waits
        slices = [(c, s, m) for c in ([cell, "ask"] if cell == "cold" else [cell])
                  for m in ("closed", "open") for s in args.shapes
                  if (s in args.open_shapes if m == "open" else ":up" not in s)]
        random.Random(f"{args.seed}:{rnd}:{cell}").shuffle(slices)
        slices.sort(key=lambda x: ":up" in x[1])  # the writes last: what they leave is written back
        if cell == "pool":  # every index's leaves read once
            for s in args.shapes:
                rng = random.Random(1)
                shape = Shape(s, args, scattered(args.rows))
                for _ in range(20 if ":up" not in s else 0):
                    must(ctl, shape.draw(rng)[0])
        for at, (c, s, mode) in enumerate(slices):
            n = int(re.search(r"\d+$", s).group())
            plan = {"cell": c, "shape": s, "seed": f"{args.seed}:{rnd}:{s}:{mode}" + (":ask" if c == "ask" else ""),
                    "seconds": args.seconds if mode == "closed" else args.open_seconds,
                    "interval": 0 if mode == "closed" else max(0.004, n * device_read_s / args.util),
                    "start": time.time() + 0.1}
            ash_from = time.clock_gettime_ns(time.CLOCK_MONOTONIC) // 1000
            s0 = snapshot(ctl, pid)
            for _role, p in clients:
                p.stdin.write(json.dumps(plan) + "\n")
                p.stdin.flush()
            outs = [(role, json.loads(p.stdout.readline())) for role, p in clients]
            d = deltas(s0, snapshot(ctl, pid))
            stmt = outs[0][1]
            hot = [x for r, o in outs if r == "hot" for x in o["late"]]
            reads = [d["waits"].get(e, {}) for e in ("io.page_read", "io.var_heap_read")]
            ran = sum(stmt["lat"])
            row = {"round": rnd, "at": at, "cell": c, "shape": s, "mode": mode,
                   "statements": len(stmt["lat"]), "stmt": pct(stmt["lat"]), "late": pct(stmt["late"]),
                   "per_s": round(len(stmt["lat"]) / max(ran, 1e-9), 1),
                   "hot": pct(hot), "reads": sum(r.get("count", 0) for r in reads),
                   "read_us": sum(r.get("total_us", 0) for r in reads),
                   "read_share": round(sum(r.get("total_us", 0) for r in reads) / max(ran * 1e6, 1), 3),
                   "parks": d["meta"]["contention_miss_reruns"],
                   "asked": stmt["asked"], "prepare_s": round(stmt["prepare_s"], 3),
                   "unsent": sum(o["unsent"] for _r, o in outs),
                   "errors": sum(o["errors"] for _r, o in outs), "wrong": sum(o["wrong"] for _r, o in outs),
                   "first_error": next((o["first_error"] for _r, o in outs if o["first_error"]), None),
                   "loadavg": os.getloadavg()[0], "interval_ms": round(plan["interval"] * 1000, 2), **d}
            if last:
                row["ash"] = ash_since(ctl, ash_from)
            results.append(row)
            with open(os.path.join(args.out, "slices.jsonl"), "a") as f:
                f.write(json.dumps(row) + "\n")
            print(f"r{rnd} {c:<4} {s:<9} {mode:<6} n={row['statements']:<6} "
                  f"p50={row['stmt'].get('p50_us')} p99={row['stmt'].get('p99_us')} "
                  f"hot p50={row['hot'].get('p50_us')} p99={row['hot'].get('p99_us')} "
                  f"reads={row['reads']} share={row['read_share']} parks={row['parks']} "
                  f"unsent={row['unsent']} err={row['errors']} wrong={row['wrong']}", flush=True)
            if ":up" in s:
                must(ctl, "SYNC")
    finally:
        for _role, p in clients:
            p.stdin.close()
            try:
                p.wait(20)
            except subprocess.TimeoutExpired:
                p.kill()
        stop_server(proc, err)


def main():
    names = lambda s: s.split(",")  # noqa: E731
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--bin")
    p.add_argument("--port", type=int, required=True)
    p.add_argument("--workdir", default=os.path.expanduser("~/bench-runs/io-af-001/s0"))
    p.add_argument("--out")
    p.add_argument("--shapes", type=names, default=SHAPES)
    p.add_argument("--open-shapes", type=names, default=OPEN_SHAPES)
    p.add_argument("--rounds", type=int, default=3)
    p.add_argument("--seconds", type=float, default=1.5)
    p.add_argument("--open-seconds", type=float, default=2.0)
    p.add_argument("--util", type=float, default=0.25,
                   help="the share of an open statement's interval its rows' device reads would fill")
    p.add_argument("--rows", type=int, default=114_688)
    p.add_argument("--pad", type=int, default=1000)
    p.add_argument("--outer-groups", type=int, default=400)
    p.add_argument("--frames", type=int, default=4096)
    p.add_argument("--frames-all", type=int, default=57344)
    p.add_argument("--hot", type=int, default=2)
    p.add_argument("--hot-rate", type=float, default=500.0, help="reads a second, each")
    p.add_argument("--probe-reads", type=int, default=4000)
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--server-cpu", default="1")
    p.add_argument("--client-cpus", default="4,5,6", help="the statement's, then the hot sessions'")
    p.add_argument("--load-only", action="store_true")
    p.add_argument("--keep-data", action="store_true", help="reuse the workdir's loaded file")
    p.add_argument("--client", action="store_true", help=argparse.SUPPRESS)
    p.add_argument("--role", help=argparse.SUPPRESS)
    p.add_argument("--index", type=int, default=0, help=argparse.SUPPRESS)
    p.add_argument("--data", help=argparse.SUPPRESS)
    p.add_argument("--pages", help=argparse.SUPPRESS)
    args = p.parse_args()
    if args.client:
        return client(args)

    os.environ.setdefault("KDS_CLIENT_TIMEOUT", "120")
    args.workdir = os.path.abspath(os.path.expanduser(args.workdir))
    os.makedirs(args.workdir, exist_ok=True)
    args.data = os.path.join(args.workdir, "af.db")
    pages = os.path.join(args.workdir, "pages.json")
    t0 = time.time()
    if not (args.keep_data and os.path.exists(args.data)):
        for name in os.listdir(args.workdir):
            if name.startswith("af.db"):
                path = os.path.join(args.workdir, name)
                shutil.rmtree(path) if os.path.isdir(path) else os.remove(path)
        oids = load(args, args.workdir)
        with open(pages, "w") as f:
            json.dump({t[3:]: page_of_rows(args.data, oids[t], args.rows) for t in ("af_b", "af_h")}, f)
    with open(pages) as f:
        sizes = {t: len(set(v[1:])) for t, v in json.load(f).items()}
    print(f"loaded in {time.time() - t0:.0f} s, {os.path.getsize(args.data) >> 20} MiB, "
          f"row pages {sizes}", flush=True)
    if args.load_only:
        return
    os.makedirs(args.out, exist_ok=True)
    open(os.path.join(args.out, "slices.jsonl"), "w").close()
    before, results = host_state(), []
    probes = [probe_device(args.data, args.probe_reads, 1)]
    print(f"device read {probes[0]}", flush=True)
    mounts = ["pool", "warm", "cold"]
    for rnd in range(1, args.rounds + 1):
        for cell in mounts:
            run_mount(args, args.workdir, rnd, cell, probes[0]["p50_us"] / 1e6, results)
        probes.append(probe_device(args.data, args.probe_reads, rnd + 1))
        mounts = mounts[1:] + mounts[:1]
    with open(os.path.join(args.out, "run.json"), "w") as f:
        json.dump({"args": {k: v for k, v in vars(args).items() if k != "client"}, "probes": probes,
                   "row_pages": sizes, "device": data_device(args.data), "host_before": before,
                   "host_after": host_state(), "cached_after": round(cached_fraction(args.data), 4),
                   "wall_s": round(time.time() - t0, 1)}, f, indent=1)


if __name__ == "__main__":
    main()
