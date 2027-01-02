#!/usr/bin/env python3
"""PLAN-AF-001-S3: the native search by distance, and the session beside it.

The volumes, the relation and the cells are `plan_af_001_s0.py`'s, whose head says what `alone`, `beside`, `warm`,
`cold`, `dist`, `seen` and `filter` are; --volumes names the directory an S0 run left them in. What differs:

    search   S0's statement, which the step chain answers now
    layer    the same with `+ 0` in the distance, which is still the query layer's: what joins this run to S0's
    range    the 10 nearest of 1,000 consecutive keys: a walk of leaves, which asks the clock a leaf at a time
    size 1   a tenant with no row: what a statement costs before its first one. `search`'s vector is parsed there,
             as text, and `dist` and `filter` have none
    probe    50 reads a second and not 200, at 10 to 30 ms apart by lot, so that it neither queues behind itself
             nor keeps step with a slice. Its samples are kept in the order they were sent

    plan_af_001_s3.py --bin BIN --volumes D --workdir D --out F.json [--rounds 2] [--dims 384,768,1536] | --report F.json
"""
import argparse
import os
import random
import struct
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import key_ab_001_close as ka  # noqa: E402
import kwp  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
import plan_af_001_s0 as s0  # noqa: E402
import type_ac_001_s4 as s4  # noqa: E402

NOBODY = 1
SQL = {**s0.SQL, "layer": s0.SQL["search"].replace("cosine_distance(v, ?)", "cosine_distance(v, ?) + 0"),
       "range": s0.SQL["search"].replace("tenant = ?", "id > ? AND id <= ?")}
NEAREST = ("search", "layer", "range")


def values(kind, size, k, pool):
    if kind == "range":
        at = k * 7919 % 190 * 1000
        keys = [at, at + size]
    else:
        first, many = s0.TENANTS[size]
        keys = [first + k % many]
    return [(s4.T_VECTOR, pool[k % 16])] * (kind in NEAREST) + [(kwp.T_INT64, struct.pack("<q", x)) for x in keys]


def reader(n, kind, size, seconds, rests, gate, pipe, stop):
    os.sched_setaffinity(0, {8})
    conn, pool, lats = kwp.Connection("127.0.0.1", s1.PORT, timeout=300), s4.vectors(n, 9, 16), []
    conn.prepare("s", SQL[kind])
    rows = 10 if kind in NEAREST and size != NOBODY else 0
    gate.wait()
    start = time.perf_counter()
    while len(lats) < 1 + rests or time.perf_counter() - start < seconds:
        sent = s0.message("s", values(kind, size, len(lats), pool), n)
        at = time.perf_counter()
        conn.sock.sendall(sent)
        ka.answer(conn, rows)
        lats.append(time.perf_counter() - at)
        if rests:
            time.sleep(lats[-1])
    wall = time.perf_counter() - start
    stop.set()
    pipe.send((wall, lats))
    conn.close()


def probe(gate, pipe, stop):
    os.sched_setaffinity(0, {10})
    conn, rng, lats = kwp.Connection("127.0.0.1", s1.PORT, timeout=300), random.Random(3), []
    conn.prepare("s", "SELECT a FROM p WHERE id = ?")
    for _ in range(5):  # its page in the pool
        conn.sock.sendall(s0.message("s", [(kwp.T_INT64, struct.pack("<q", 1))], 0))
        ka.answer(conn, 1)
    gate.wait()
    due = time.perf_counter()
    while True:
        due += rng.uniform(0.010, 0.030)
        while time.perf_counter() < due:
            if stop.is_set():
                pipe.send(lats)
                return conn.close()
        conn.sock.sendall(s0.message("s", [(kwp.T_INT64, struct.pack("<q", rng.randint(1, 100)))], 0))
        ka.answer(conn, 1)
        lats.append(time.perf_counter() - due)


def plan(state, n):
    """A state's cells: kind, rows, how, seconds. The gate's are the longest."""
    if state == "warm":
        for size in s0.TENANTS:
            for kind in ("search", "dist", "filter") + ("seen",) * (size in (1000, 10_000)) + ("layer",) * (n == 768 and size in (1000, 10_000)):
                yield kind, size, "alone", 1
        for size in (1000, 10_000, 100_000):
            for kind in ("search", "filter"):
                yield kind, size, "beside", 6 if size == 1000 else 3
    else:
        yield from (("search", size, "alone", 1.5) for size in (100, 1000, 10_000))
        yield from (("search", 1000, "beside", 6), ("filter", 1000, "beside", 6), ("search", 10_000, "beside", 3), ("range", 1000, "beside", 3))
    yield None, 0, "beside", 3


def run(args, out):
    dims = [int(x) for x in args.dims.split(",")]
    for r in range(args.rounds + 1):
        for n in dims if r % 2 == 0 else dims[::-1]:
            for state, frames in s0.FRAMES.items():
                was, last = s1.host(), r == args.rounds
                with ka.server(args, "A", f"{args.volumes}/n{n}", 1, frames, s0.QUIET) as s:
                    stop, dropper = threading.Event(), None
                    if state == "warm":
                        s0.walk(s, n)
                    else:
                        dropper = threading.Thread(target=s4.forget, args=(f"{args.workdir}/run/kds.db", stop))
                        dropper.start()
                    try:
                        for kind, size, how, seconds in plan(state, n):
                            out.append({"part": "cell", "round": r, "sampled": last, "N": n, "state": state, "arm": str(kind),
                                        "config": f"N {n} {state} {size} {how}", "size": size, "how": how, "host": was,
                                        **s0.cell(s, n, kind, size, how, seconds, last)})
                            ka.save(args, out)
                    finally:
                        stop.set()
                        if dropper:
                            dropper.join()
    if 768 in dims:
        s0.peaks(args, f"{args.volumes}/n768", 768, out)
    for n in dims:
        s0.perf(args, f"{args.volumes}/n{n}", n, out, (("search", (NOBODY, 1000, 10_000)), ("dist", (1000,)), ("seen", (1000,))))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for a in ("bin", "volumes", "workdir", "out", "report"):
        p.add_argument("--" + a)
    p.add_argument("--rounds", type=int, default=2)
    p.add_argument("--dims", default="384,768,1536")
    args = p.parse_args()
    if args.report:
        return s0.report(args.report)
    os.makedirs(args.workdir)
    args.a = args.b = args.bin
    s0.TENANTS[NOBODY] = (900_000, 1)
    s0.reader, s0.probe = reader, probe
    run(args, [])


if __name__ == "__main__":
    main()
