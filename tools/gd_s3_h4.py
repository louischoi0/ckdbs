#!/usr/bin/env python3
"""GD-S3's reading of H4: the frame cache's own counters around each shape.

`instructions/v3.2.0/workorder-gd-coroutine-frame-cost.md` (GD-S3, H4, GD-R4).
Runs a `Release` `kds_server` built with `KDS_CORO_FRAME_CACHE` and, per
shape of GD-Q2 (`tools/gd_census.py`'s, by import): preloads, warms every
session, reads `sys.meta`'s `sched_coro_frame_*` fields on every connection, runs
K statements a session, and reads the fields again.

    gd_s3_h4.py --bin SERVER --workdir D --out H4.json [--cores 1,4] [--k 1000]
                [--windows W] [--shapes a,b]

`--windows W` (GD-S4) runs a shape's window W times on the same sessions and
keeps each window's reading beside the whole run's; `--shapes` keeps the
named shapes only. `named` inserts and is bounded by the relation's rows, so
it is not a shape for many windows.

`sys.meta`'s fields are the reading session's core's, so a cell's figure is
taken per core: for each core any connection read, the last reading before
the window and the first after it. A reading is itself a statement on that
core, and a core's counters also move for the other sessions on it, which is
what a core's delta is meant to hold. A connection the placer moved between
its two readings names two cores and is in each core's readings where it
stood.

What answers H4: `global_allocs` moved by 0 over a window on every core that
recycled a frame in it (a core that recycled none is marked `vacuous` and
answers nothing) and `foreign_frees` is 0 at the end. `recycled` over the
statements run is the frames a statement made. `foreign_frees` is a core's:
a frame freed by a thread that is no reactor is not seen here, and
`tools/gd_census.py` is the reading that sees every thread.
"""
import argparse, json, os, sys, threading, time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gd_census  # noqa: E402

FIELDS = ("sched_coro_frame_recycled", "sched_coro_frame_global_allocs",
          "sched_coro_frame_foreign_frees", "sched_coro_frame_cached_bytes")


def read_meta(conn):
    rows = conn.execute("SELECT * FROM sys.meta")[1]
    out = {}
    for _section, field, value in rows:
        f = field.decode()
        if f == "core" or f in FIELDS:
            out[f] = int(value.decode())
    missing = [f for f in FIELDS + ("core",) if f not in out]
    if missing:
        raise SystemExit(f"sys.meta has no {missing}: a build without the fields")
    return out


def cell(srv, shape, n, cores, sessions, k, warm, tag, windows=1):
    admin = srv.conn()
    run = gd_census.make_shape(admin, shape, f"t_{tag}", n, 7000, sessions)
    admin.close()
    conns = [srv.conn() for _ in range(sessions)]
    if shape == "named":
        warm = min(warm, n // (4 * sessions))
        k = min(k, n // sessions - warm)
    for i, c in enumerate(conns):
        run(c, warm, 100 + i)
    marks = [[read_meta(c) for c in conns]]
    done, failed = [0] * sessions, []
    for w in range(windows):
        if failed:
            break

        def work(i):
            try:
                # A multiple of 100 a window: `update1` deals a session its
                # rows by `salt % 100`, which must stay the session's.
                done[i] += run(conns[i], k, 1000 + i + 10000 * w)
            except BaseException as e:
                failed.append(e)
        threads = [threading.Thread(target=work, args=(i,)) for i in range(sessions)]
        for t in threads:
            t.start()
        for t in threads:
            t.join()
        marks.append([read_meta(c) for c in conns])
    for c in conns:
        c.close()
    if failed:
        raise SystemExit(f"{shape} n={n} cores={cores}: {failed[0]!r}")
    out = {"shape": shape, "n": n, "cores": cores, "sessions": sessions,
           "statements": sum(done), "per_core": per_core_delta(marks[0], marks[-1]),
           "before": marks[0], "after": marks[-1]}
    if windows > 1:
        # Each window on the sessions the one before it left: a class's peak
        # of live frames that has stopped rising reads 0 from there on.
        out["windows"] = [per_core_delta(marks[w], marks[w + 1]) for w in range(windows)]
    return out


def per_core_delta(before, after):
    per_core = {}
    for core in sorted({m["core"] for m in before + after}):
        b = [m for m in before if m["core"] == core]
        a = [m for m in after if m["core"] == core]
        if not b or not a:
            per_core[core] = {"readings": "one side only"}
            continue
        per_core[core] = {f[len("sched_coro_frame_"):]: a[0][f] - b[-1][f] for f in FIELDS[:3]}
        per_core[core]["cached_bytes_after"] = a[-1]["sched_coro_frame_cached_bytes"]
        per_core[core]["foreign_frees_total"] = a[-1]["sched_coro_frame_foreign_frees"]
        per_core[core]["readings"] = [len(b), len(a)]
        # A core no frame was recycled on in the window answers nothing.
        per_core[core]["vacuous"] = per_core[core]["recycled"] == 0
    return per_core


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--bin", required=True)
    p.add_argument("--workdir", required=True)
    p.add_argument("--out", required=True)
    p.add_argument("--cores", default="1,4")
    p.add_argument("--n", type=int, default=1000)
    p.add_argument("--k", type=int, default=1000)
    p.add_argument("--warm", type=int, default=200)
    p.add_argument("--sessions-per-core", type=int, default=2)
    p.add_argument("--windows", type=int, default=1)
    p.add_argument("--shapes", default=None)
    a = p.parse_args()
    known = gd_census.M1 + ["named_point", "join_point", "range201", "update1_group"]
    wanted = a.shapes.split(",") if a.shapes else known
    if [x for x in wanted if x not in known]:
        raise SystemExit(f"--shapes: not a shape: {[x for x in wanted if x not in known]}")
    if a.windows > 1 and "named" in wanted:
        raise SystemExit("--windows above 1 cannot run `named`: its keys run out; name --shapes")
    os.makedirs(a.workdir, exist_ok=True)
    cells, port, t0 = [], 15791, time.time()
    for cores in [int(x) for x in a.cores.split(",")]:
        sessions = 1 if cores == 1 else cores * a.sessions_per_core
        for durability, shapes in (("relaxed", gd_census.M1 + ["named_point", "join_point",
                                                              "range201"]),
                                   ("group", ["update1_group"])):
            if not [x for x in shapes if x in wanted]:
                continue
            srv = gd_census.Server(a.bin, a.workdir, f"h4c{cores}{durability}", port, cores,
                                   durability, census=False)
            port += 1
            try:
                for shape in shapes:
                    if shape not in wanted:
                        continue
                    cells.append(cell(srv, shape, a.n, cores, sessions, a.k, a.warm,
                                      f"{shape}_{a.n}", a.windows))
                    print(f"cores={cores} {shape}: "
                          f"{json.dumps(cells[-1].get('windows', cells[-1]['per_core']))}",
                          flush=True)
            finally:
                srv.stop()
    with open(a.out, "w") as f:
        json.dump({"bin": a.bin, "seconds": round(time.time() - t0, 1), "args": vars(a),
                   "cells": cells}, f, indent=1)


if __name__ == "__main__":
    main()
