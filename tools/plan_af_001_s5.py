#!/usr/bin/env python3
"""PLAN-AF-001-S5: how many rows an exact search answers in 1, 5 and 10 ms, and C02 beside a stream of searches.

    count    `cores = 1`, one session with nobody beside it: S3's `search` over a run of consecutive tenants, so that the rows
             it computes a distance for are any multiple of 10. --volumes names S0's; 3,000 rows of the tenant of 100,000 are
             moved to 300 tenants of 10 first, on a copy, for the counts to 500, and the tenants of 100 serve the rest. Warm
             and cold as `plan_af_001_s0.py`'s head says. `line` is S3's own statement at 1,000 rows, one tenant, beside
             which the same count by tenants of 100 is read
    stream   `cores = 4`, the archive's C02 (1 warehouse, 16 terminals, templates `mixed`, 2 s and 10 s) on a volume that also
             holds `d` at 768 dimensions, the pool holding both. Arms: `B none`, no search; `B 200/s` and `A 200/s`, one
             session asking for the 10 nearest of 1,000 rows 200 times a second, timed from the instant each was due;
             `B flat`, that session with no pause

The log is on tmpfs, the data file under --workdir (`DEV-TMPFS`). The last round is read under ASH at 10 Hz and is in no median.

    plan_af_001_s5.py --only count|stream --a BIN --b BIN [--volumes D] [--oltpc BIN] --workdir D --out F.json [--rounds N]
                      [--dims 384,768,1536] [--warehouses 1] [--arms A,B] | --report F.json
"""
import argparse
import collections
import json
import multiprocessing
import os
import shutil
import statistics
import struct
import subprocess
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import key_ab_001_close as ka  # noqa: E402
import kwp  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
import plan_af_001_s0 as s0  # noqa: E402
import type_ac_001_s4 as s4  # noqa: E402
from plan_ae_001_arms import analyze, fetch  # noqa: E402

LINE = s0.SQL["search"]
RUN = LINE.replace("tenant = ?", "tenant >= ? AND tenant <= ?")
BARS = (1, 5, 10)
FRAMES = 458752  # holds `d` at 768 dimensions beside ten warehouses; 393,216 in stream-1, which had one
SMALL = 3000  # the first of the 300 tenants of 10 rows
SIZES = {("warm", 384): (700, 800, 900, 1000, 1100, 5000, 5500, 6000, 6500, 7000, 11000, 12000, 13000, 14000, 15000),
         ("warm", 768): (500, 600, 700, 800, 900, 4000, 4500, 5000, 5500, 6000, 9000, 10000, 11000, 12000, 13000),
         ("warm", 1536): (400, 500, 600, 700, 800, 3000, 3500, 4000, 4500, 5000, 7000, 8000, 9000, 10000, 11000),
         ("cold", 384): (10, 20, 30, 40, 100, 130, 160, 190, 220, 280, 320, 360, 400, 450),
         ("cold", 768): (10, 20, 30, 40, 100, 130, 160, 190, 220, 250, 290, 330, 370, 410),
         ("cold", 1536): (10, 20, 30, 40, 70, 100, 130, 160, 190, 220, 250, 280, 310, 350)}


def tenants(size, k):
    """The k-th run of tenants holding `size` rows."""
    first, many, each = (SMALL, 300, 10) if size <= 500 else (1000, 300, 100)
    wide = size // each
    at = first + k * max(1, wide) % (many - wide + 1)
    return at, at + wide - 1


def reader(n, sql, size, seconds, gate, pipe, rate=0, stop=None):
    """One session's searches: for `seconds`, or until `stop`; `rate` a second, or with no pause."""
    os.sched_setaffinity(0, {8})
    conn, pool, lats = kwp.Connection("127.0.0.1", s1.PORT, timeout=300), s4.vectors(n, 9, 16), []
    conn.prepare("s", sql)
    gate.wait()
    start = due = time.perf_counter()
    while not stop.is_set() if stop else time.perf_counter() - start < seconds:
        k = len(lats)
        keys = tenants(size, k) if sql == RUN else (100 + k % 30,)
        sent = s0.message("s", [(s4.T_VECTOR, pool[k % 16])] + [(kwp.T_INT64, struct.pack("<q", x)) for x in keys], n)
        while rate and time.perf_counter() < due:
            time.sleep(0.0001)
        at = due if rate else time.perf_counter()
        conn.sock.sendall(sent)
        ka.answer(conn, 10)
        lats.append(time.perf_counter() - at)
        due += 1 / rate if rate else 0
    pipe.send((time.perf_counter() - start, lats))
    conn.close()


def begin(*args, **kw):
    ctx = multiprocessing.get_context("fork")
    gate, (here, there) = ctx.Barrier(2), ctx.Pipe(False)
    p = ctx.Process(target=reader, args=(*args, gate, there), kwargs=kw, daemon=True)
    p.start()
    there.close()
    gate.wait(60)
    return p, here


def small_tenants(args, n):
    base = f"{args.workdir}/n{n}"
    s = s1.Server(args.b, f"{args.volumes}/n{n}", base, 4, 262144, s0.QUIET, new=False)
    try:
        ids = [r[0] for r in fetch(s.conn, "SELECT id FROM d WHERE tenant = 1 ORDER BY id LIMIT 99000")][::33]
        for k in range(300):  # every 300th of them, so that a tenant's ten lie apart
            s.conn.execute(f"UPDATE d SET tenant = {SMALL + k} WHERE id IN ({','.join(map(str, ids[k::300]))})")
        got = {str(r[0]) for r in fetch(s.conn, f"SELECT COUNT(*) FROM d WHERE tenant >= {SMALL} AND tenant < {SMALL + 300} GROUP BY tenant")}
        if got != {"10"}:
            raise SystemExit(f"small tenants hold {got}")
    finally:
        s.stop(keep=True)
    shutil.move(s1.WAL, base + "/wal")
    return base


def count(args, out):
    dims = [int(x) for x in args.dims.split(",")]
    bases = {n: small_tenants(args, n) for n in dims}
    for r in range(args.rounds + 1):
        for n in dims if r % 2 == 0 else dims[::-1]:
            for state, frames in s0.FRAMES.items():
                was, last = s1.host(), r == args.rounds
                with ka.server(args, "B", bases[n], 1, frames, s0.QUIET) as s:
                    if r == 0 and state == "warm":
                        vector = "'[" + ",".join(["0.5"] * n) + "]'"
                        out.append({"part": "plan", "config": f"N {n}", "arm": "-", "text": [
                            [x[-400:] for x in map(str, analyze(s.conn, RUN.replace("cosine_distance(v, ?)", f"cosine_distance(v, {vector})")
                                                               .replace("?", str(a), 1).replace("?", str(b), 1))[-3:])]
                            for a, b in (tenants(200, 0), tenants(1000, 0))]})
                    stop, dropper = threading.Event(), None
                    if state == "warm":
                        s0.walk(s, n)
                        fetch(s.conn, f"SELECT COUNT(*) FROM d WHERE tenant >= {SMALL} AND tenant < {SMALL + 300}")
                    else:
                        dropper = threading.Thread(target=s4.forget, args=(f"{args.workdir}/run/kds.db", stop))
                        dropper.start()
                    try:
                        cells = [("run", size) for size in SIZES[state, n]] + [("line", 1000), ("run", 1000)]
                        for kind, size in cells if r % 2 == 0 else cells[::-1]:
                            before = ka.sampled(s.conn) if last else None
                            cpu, io = dk_close.cpu_ns(s.proc.pid), s1.io_of(s.proc.pid)
                            p, here = begin(n, RUN if kind == "run" else LINE, size, 0.6 if last else 2 if size > (2000 if state == "warm" else 50) else 1)
                            wall, lats = here.recv()
                            cpu, now = dk_close.cpu_ns(s.proc.pid) - cpu, s1.io_of(s.proc.pid)
                            p.join()
                            row = {"part": "count", "round": r, "sampled": last, "N": n, "state": state, "arm": kind, "size": size,
                                   "config": f"N {n} {state} {size}", "host": was, "tps": len(lats) / wall, "raw": [round(x, 7) for x in lats],
                                   "cpu_us": cpu / 1e3 / len(lats), "read_row": (now["read_bytes"] - io["read_bytes"]) / 8192 / len(lats) / size}
                            if last:
                                row["waits"] = ka.sampled(s.conn, before)
                            out.append(row)
                            ka.save(args, out)
                    finally:
                        stop.set()
                        if dropper:
                            dropper.join()


STREAM = {"B none": ("B", None), "B 200/s": ("B", 200), "A 200/s": ("A", 200), "B flat": ("B", 0)}


def stream(args, out):
    n, conn, base = 768, f"127.0.0.1:{s1.PORT}", f"{args.workdir}/base"
    s = s1.Server(args.a, None, base, 4, FRAMES, f"kwp_port = {s0.LOAD_PORT}\n" + s1.C02, new=False)
    try:
        subprocess.run([args.oltpc, "load", "--engine", "kds", "--conn", conn, "--warehouses", str(args.warehouses), "--threads", "4", "--seed", "1",
                        "--out", f"{args.workdir}/load.json"], check=True, stdout=subprocess.DEVNULL)
        s.conn.execute(f"CREATE TABLE d (id int64 PRIMARY KEY, tenant int64, a int64, note char(64), v vector({n})) BTREE")
        s0.load(n)
        s.conn.execute("CREATE INDEX d_tenant ON d (tenant)")
    finally:
        s.stop(keep=True)
    for r in range(args.rounds + 1):
        names = args.arms.split(",")
        at = r % len(names)
        for arm in names[at:] + names[:at]:
            binary, rate = STREAM[arm]
            was, last = s1.host(), r == args.rounds
            with ka.server(args, binary, base, 4, FRAMES, s1.C02) as s:
                fetch(s.conn, "SELECT COUNT(*) FROM d WHERE v = '[" + ",".join(["0.5"] * n) + "]'")
                fetch(s.conn, "SELECT COUNT(*) FROM d WHERE tenant >= 100 AND tenant < 130")
                before, stop = ka.sampled(s.conn) if last else None, multiprocessing.get_context("fork").Event()
                cpu = dk_close.cpu_ns(s.proc.pid)
                if rate is not None:
                    p, here = begin(n, LINE, 1000, 0, rate=rate, stop=stop)
                subprocess.run(["taskset", "-c", "4-7", args.oltpc, "run", "--engine", "kds", "--conn", conn, "--warehouses", str(args.warehouses),
                                "--terminals", "16", "--rampup", "2", "--measure", "10", "--seed", str(r + 1), "--templates", "mixed",
                                "--out", f"{args.workdir}/run.json"], check=True, stdout=subprocess.DEVNULL)
                stop.set()
                d = json.load(open(f"{args.workdir}/run.json"))
                row = {"part": "stream", "round": r, "sampled": last, "config": f"{args.warehouses} warehouses", "arm": arm, "host": was,
                       "tps": d["throughput"]["tpm"] / 60, "failed": d["failed"],
                       "lat": {t: {p: v[p + "_ms"] * 1e3 for p in ("p50", "p95", "p99")} for t, v in d["tx"].items()}}
                if rate is not None:
                    wall, lats = here.recv()
                    p.join()
                    row["search"] = {"tps": len(lats) / wall, **s1.dist(lats)}
                row["cpu_s"] = (dk_close.cpu_ns(s.proc.pid) - cpu) / 1e9
                if last:
                    row["waits"] = ka.sampled(s.conn, before)
                out.append(row)
                ka.save(args, out)


def waits_line(w, ops=1):
    top = sorted(w["waits"].items(), key=lambda x: -x[1][1])[:5]
    return (", ".join(f"{e} {100 * c / max(1, w['samples']):.0f} %" for e, c in list(w["ash"].items())[:5]) + f" of {w['samples']}; "
            + ", ".join(f"{e} {us / ops:,.0f} us" for e, (_, us) in top))


def report(path):
    rows, groups = json.load(open(path)), collections.defaultdict(list)
    for r in rows:
        if r["part"] == "plan":
            print(r["config"], *r["text"], sep="\n   ")
        if r["part"] == "count":
            groups[r["state"], r["N"]].append(r)
    for (state, n), got in sorted(groups.items(), key=str):
        print(f"\n{state} N {n}")
        under = {b: [0, 0, True] for b in BARS}
        for kind, size in sorted({(r["arm"], r["size"]) for r in got}, key=lambda x: (x[0] == "line", x[1])):
            mine = [r for r in got if (r["arm"], r["size"]) == (kind, size)]
            timed = [r for r in mine if not r["sampled"]]
            p = s1.dist([x for r in timed for x in r["raw"]])
            by = [s1.dist(r["raw"])["p99"] for r in timed]
            print(f"  {kind:4} {size:6,}  {statistics.median(r['tps'] for r in timed):9,.1f} tps  us "
                  + "/".join(f"{p[q]:,.0f}" for q in ("p0", "p25", "p50", "p95", "p99", "p99.9")) + f" of {p['n']}, p99 by round "
                  + ", ".join(f"{x:,.0f}" for x in by) + f"  cpu {statistics.median(r['cpu_us'] for r in timed):,.0f} us"
                  f"  reads a row {statistics.median(r['read_row'] for r in timed):.2f}")
            if kind == "run":
                for b, u in under.items():
                    if max(by) >= b * 1000:
                        u[2] = False
                    elif u[2]:
                        u[0] = size
                    u[1] = size if p["p99"] < b * 1000 else u[1]
            for r in mine:
                if r["sampled"]:
                    print("        sampled", waits_line(r["waits"], len(r["raw"])))
        for b, (every, pooled, _) in under.items():
            print(f"  p99 under {b} ms: to {every:,} rows, in every round and at every smaller count; the largest count under it pooled {pooled:,}")
    mine = [r for r in rows if r["part"] == "stream"]
    for arm in [a for a in STREAM if any(r["arm"] == a for r in mine)]:
        timed = [r for r in mine if r["arm"] == arm and not r["sampled"]]
        mid = lambda f: statistics.median(f(r) for r in timed)
        tps = [r["tps"] for r in timed]
        print(f"\n{arm}: {mid(lambda r: r['tps']):,.0f} tps ({min(tps):,.0f} to {max(tps):,.0f}), failed {sum(r['failed'] for r in timed)}, "
              f"server CPU {mid(lambda r: r['cpu_s']):.1f} s")
        for t in timed[0]["lat"]:
            print(f"   {t:13} " + " ".join(f"{p} {mid(lambda r: r['lat'][t][p]):,.0f} ({min(r['lat'][t][p] for r in timed):,.0f} to "
                                           f"{max(r['lat'][t][p] for r in timed):,.0f})" for p in ("p50", "p95", "p99")))
        if "search" in timed[0]:
            print("   search        " + f"{mid(lambda r: r['search']['tps']):,.0f} a second, us " + "/".join(
                f"{mid(lambda r: r['search'][q]):,.0f}" for q in ("p0", "p25", "p50", "p95", "p99", "p99.9")))
        for r in mine:
            if r["arm"] == arm and r["sampled"]:
                print("   sampled", f"{r['tps']:,.0f} tps;", waits_line(r["waits"], r["tps"] * 12))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for a in ("only", "a", "b", "volumes", "oltpc", "workdir", "out", "report"):
        p.add_argument("--" + a)
    p.add_argument("--rounds", type=int, default=2)
    p.add_argument("--dims", default="384,768,1536")
    p.add_argument("--warehouses", type=int, default=1, help="stream: 10 is C01's")
    p.add_argument("--arms", default=",".join(STREAM), help="stream")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    os.makedirs(args.workdir)
    {"count": count, "stream": stream}[args.only](args, [])


if __name__ == "__main__":
    main()
