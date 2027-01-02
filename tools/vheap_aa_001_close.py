#!/usr/bin/env python3
"""VHEAP-AA-001's close: the var-heap's release and reuse, the opening commit (`A`, and `A2` the
same file, the noise floor) against the closing one (`B`). No superblock moved, so both open copies
of one volume the opening commit loaded.

    oltpc    the archive's C01 (10 warehouses, 16 terminals), C02 (1, 16) and C04 (10, 1) at a pool
             that holds them, and C03 cut to what fits the time: C01's volume under a pool of 32,768
             frames (256 MiB), a fresh copy each load, so its pages are not in the system's cache
             either. `cores = 4`, templates `mixed`, whose Payment assigns `c_data`: a value that spills
             only once payments have lengthened it, so these cells supersede few.
    updates  `cores = 1`, 16 sessions with no pause, `UPDATE ... WHERE id = ?` on named statements:
             `plain`, an int64 of a relation with no column that can spill (H6); `spill 200 B` and
             `spill 3072 B`, a bytea assigned whole. `--period`: those two for 16 s at the default
             checkpoint cadence, so each page's image at its first write after one is in its share.
    `--rest S`: S seconds of idle before each oltpc load, for the drive under the data file.
    idle     no client but the one that counts: the server's CPU a second, `cores = 1`.

The log is on tmpfs (`DEV-TMPFS`). The arms of a round are rotated, the last round is read under ASH at
10 Hz and is in no median. Each cell keeps the log's end, `pages_allocated` and the driver's counters
before and after.

    vheap_aa_001_close.py --a BIN --b BIN --oltpc BIN --workdir D --out F.json
                          --only oltpc|updates|idle [--rounds N] [--period] [--rest S] [--scenarios C01,C02,C03,C04]
    vheap_aa_001_close.py --report F.json
"""
import argparse
import json
import multiprocessing
import os
import random
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import key_ab_001_close as ka  # noqa: E402
import kwp  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
from plan_ae_001_arms import fetch  # noqa: E402

# warehouses, terminals, frames, seconds of ramp-up
SCENARIOS = {"C01": (10, 16, 262144, 2), "C02": (1, 16, 262144, 2), "C03": (10, 16, 32768, 5), "C04": (10, 1, 262144, 2)}
UPDATES = {"plain": (None, 200_000), "spill 200 B": (200, 50_000), "spill 3072 B": (3072, 20_000)}
SESSIONS = 16


def meta(conn):
    out = {}
    for r in fetch(conn, "SELECT * FROM sys.meta"):
        name, value = str(r[1]), str(r[2])
        if name.startswith(("owed_", "varheap_")) or name in ("wal_append_lsn", "pages_allocated", "wal_syncs"):
            out[name] = int(value)
    return out


def delta(was, now):
    return {k: v if k.endswith(("_pending", "_listed", "_offered")) else v - was.get(k, 0) for k, v in now.items()}


def oltpc(args, out):
    conn = f"127.0.0.1:{s1.PORT}"

    def volume(w):
        return ka.make(args, "A", f"w{w}", lambda *_: subprocess.run(
            [args.oltpc, "load", "--engine", "kds", "--conn", conn, "--warehouses", str(w), "--threads", "4",
             "--seed", "1", "--out", f"{args.workdir}/load.json"], check=True, stdout=subprocess.DEVNULL))
    chosen = {c: SCENARIOS[c] for c in args.scenarios.split(",")}
    bases = {w: volume(w) for w in sorted({v[0] for v in chosen.values()})}
    for r in range(args.rounds + 1):
        for c, (w, terminals, frames, ramp) in chosen.items():
            for arm in ka.turned(r):
                time.sleep(args.rest)
                was = s1.host()
                with ka.server(args, arm, bases[w], 4, frames, s1.C02) as s:
                    counted = meta(s.conn)
                    before = ka.sampled(s.conn) if r == args.rounds else None
                    cpu, io = dk_close.cpu_ns(s.proc.pid), s1.io_of(s.proc.pid)
                    subprocess.run(["taskset", "-c", "4-7", args.oltpc, "run", "--engine", "kds", "--conn", conn,
                                    "--warehouses", str(w), "--terminals", str(terminals), "--rampup", str(ramp),
                                    "--measure", str(args.measure), "--seed", str(r + 1), "--templates", "mixed",
                                    "--out", f"{args.workdir}/run.json"], check=True, stdout=subprocess.DEVNULL)
                    cpu, now = dk_close.cpu_ns(s.proc.pid) - cpu, s1.io_of(s.proc.pid)
                    d = json.load(open(f"{args.workdir}/run.json"))
                    tps = d["throughput"]["tpm"] / 60
                    ops = tps * (args.measure + ramp)
                    out.append({"part": "oltpc", "round": r, "sampled": before is not None, "config": c, "arm": arm,
                                "host": was, "tps": tps, "failed": d["failed"], "cpu_us_op": cpu / 1e3 / ops, "ops": ops,
                                "read_bytes": now["read_bytes"] - io["read_bytes"], "meta": delta(counted, meta(s.conn)),
                                "lat": {t: {"n": v["commits"], "p50": v["p50_ms"] * 1e3, "p99": v["p99_ms"] * 1e3}
                                        for t, v in d["tx"].items()}})
                    if before is not None:
                        out.append({"part": "waits", "arm": arm, "config": c, "ops": ops, **ka.sampled(s.conn, before)})
                    ka.save(args, out)


def tables(args):
    def build(conn, _):
        for name, (size, rows) in UPDATES.items():
            t = name.split(" B")[0].replace(" ", "_")
            conn.execute(f"CREATE TABLE {t} (id int64 PRIMARY KEY, v {'bytea' if size else 'int64'}) BTREE")
            step = max(1, min(500, 200_000 // (size or 200)))
            rng = random.Random(1)
            for at in range(1, rows + 1, step):
                conn.execute(f"INSERT INTO {t} VALUES " + ",".join(
                    f"({i}, " + (f"'{rng.randbytes(size).hex()}'" if size else "0") + ")"
                    for i in range(at, min(rows + 1, at + step))))
    return ka.make(args, "A", "updates", build)


def updater(name, k, seconds, gate, pipe):
    os.sched_setaffinity(0, {8 + k % 16})
    size, rows = UPDATES[name]
    t = name.split(" B")[0].replace(" ", "_")
    rng, conn = random.Random(k), kwp.Connection("127.0.0.1", s1.PORT, timeout=60)
    conn.prepare("u", f"UPDATE {t} SET v = ? WHERE id = ?")
    pool = [rng.randbytes(size or 8) for _ in range(64)]
    kind = kwp.T_BYTEA if size else kwp.T_INT64
    lats = []
    gate.wait()
    start = time.perf_counter()
    while True:
        value, key = pool[rng.randrange(64)], rng.randint(1, rows).to_bytes(8, "little")
        w = kwp._Writer().s("q").s("u").u16(2)
        w.u32(kind).u32(0).u32(len(value)).raw(value).u32(kwp.T_INT64).u32(0).u32(8).raw(key)
        sent = (kwp.frame(kwp.C_BIND, w.take()) + kwp.frame(kwp.C_EXECUTE, kwp._Writer().s("q").u32(0).take())
                + kwp.frame(kwp.C_CLOSE, kwp._Writer().u8(2).s("q").take()) + kwp.frame(kwp.C_SYNC))
        at = time.perf_counter()
        if at - start >= seconds:
            break
        conn.sock.sendall(sent)
        ka.answer(conn, 1)
        lats.append(time.perf_counter() - at)
    pipe.send((time.perf_counter() - start, lats))
    conn.close()


def updates(args, out):
    base, ctx = tables(args), multiprocessing.get_context("fork")
    for r in range(args.rounds + 1):
        for arm in ka.turned(r):
            for name in UPDATES:
                was, last = s1.host(), r == args.rounds
                period = args.period and name != "plain"
                seconds = 16 if period else args.cell_s
                extra = "checkpoint_interval_ms = 15000\n" if period else ka.NO_CHECKPOINT
                with ka.server(args, arm, base, 1, 262144, extra) as s:
                    counted, before = meta(s.conn), ka.sampled(s.conn) if last else None
                    gate, kids = ctx.Barrier(SESSIONS + 1), []
                    for k in range(SESSIONS):
                        here, there = ctx.Pipe(False)
                        p = ctx.Process(target=updater, args=(name, k, seconds, gate, there), daemon=True)
                        p.start()
                        there.close()
                        kids.append((p, here))
                    gate.wait(60)
                    cpu = dk_close.cpu_ns(s.proc.pid)
                    got = [here.recv() for _, here in kids]
                    cpu, end = dk_close.cpu_ns(s.proc.pid) - cpu, meta(s.conn)
                    for p, _ in kids:
                        p.join()
                    lats = [x for _, xs in got for x in xs]
                    n, wall = len(lats), statistics.mean(g[0] for g in got)
                    out.append({"part": "updates", "round": r, "sampled": last, "config": name, "arm": arm, "host": was,
                                "tps": n / wall, "ops": n, "busy": cpu / 1e9 / wall, "cpu_us_op": cpu / 1e3 / n,
                                "meta": delta(counted, end), "lat": {"update": s1.dist(lats)}})
                    if last:
                        out.append({"part": "waits", "arm": arm, "config": name, "ops": n, **ka.sampled(s.conn, before)})
                    ka.save(args, out)


def idle(args, out):
    base = tables(args)
    for r in range(args.rounds):
        for arm in ka.turned(r):
            with ka.server(args, arm, base, 1, 65536, ka.NO_CHECKPOINT) as s:
                time.sleep(1)
                cpu, at = dk_close.cpu_ns(s.proc.pid), time.perf_counter()
                time.sleep(args.cell_s)
                out.append({"part": "idle", "round": r, "arm": arm, "config": "idle",
                            "cpu_us_s": (dk_close.cpu_ns(s.proc.pid) - cpu) / 1e3 / (time.perf_counter() - at)})
                ka.save(args, out)


def report(path):
    rows = json.load(open(path))
    for part in ("oltpc", "updates"):
        for c in dict.fromkeys(r["config"] for r in rows if r["part"] == part):
            mine = [r for r in rows if r["part"] == part and r["config"] == c]
            ka.compare(mine, c, ka.outside)
            for arm in ka.ARMS:
                timed = [r for r in mine if r["arm"] == arm and not r["sampled"]]
                mid = lambda f: statistics.median(f(r) for r in timed)
                print(f"    {arm:3} log B/op {mid(lambda r: r['meta']['wal_append_lsn'] / r['ops']):,.0f}"
                      f"  pages grown {mid(lambda r: r['meta']['pages_allocated']):,.0f}"
                      f"  read MB {mid(lambda r: r.get('read_bytes', 0) / 1e6):,.0f}"
                      + "".join(f"  {k} {mid(lambda r: r['meta'].get(k, 0)):,.0f}" for k in (
                          "owed_values_noted", "owed_values_released", "owed_values_pending", "owed_values_dropped",
                          "varheap_slots_filled", "varheap_slots_handed", "varheap_slots_offered", "varheap_pages_set_back") if arm == "B"))
    for arm in ka.ARMS:
        cpu = [r["cpu_us_s"] for r in rows if r["part"] == "idle" and r["arm"] == arm]
        if cpu:
            print(f"idle {arm}: CPU us a second, median {statistics.median(cpu):,.0f}, {min(cpu):,.0f} to {max(cpu):,.0f}")
    for r in rows:
        if r["part"] == "waits":
            print("\nwaits", r["arm"], r["config"], "samples", r["samples"],
                  [(e, round(100 * n / r["samples"], 1)) for e, n in list(r["ash"].items())[:5]])
            print("  an operation, us:", [(k, round(v[1] / r["ops"], 1)) for k, v in
                                          sorted(r["waits"].items(), key=lambda x: -x[1][1])[:6]])


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for a in ("a", "b", "oltpc", "workdir", "out", "only", "report"):
        p.add_argument("--" + a)
    p.add_argument("--rounds", type=int, default=5)
    p.add_argument("--measure", type=int, default=10)
    p.add_argument("--cell-s", type=float, default=3)
    p.add_argument("--period", action="store_true", help="the spill cells run 16 s, one default checkpoint period")
    p.add_argument("--rest", type=float, default=0, help="idle seconds before each oltpc load")
    p.add_argument("--scenarios", default=",".join(SCENARIOS))
    args = p.parse_args()
    if args.report:
        return report(args.report)
    os.makedirs(args.workdir, exist_ok=True)
    out = []
    {"oltpc": oltpc, "updates": updates, "idle": idle}[args.only](args, out)


if __name__ == "__main__":
    main()
