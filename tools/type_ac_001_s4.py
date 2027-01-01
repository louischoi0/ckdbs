#!/usr/bin/env python3
"""TYPE-AC-001-S4: a vector in its row against the same vector in the var-heap, by dimension.

One binary. For each N a volume holds two btrees of `--rows` rows, alike but for where `v vector(N)`
is kept: `t_in` and `t_out`. A row's other columns are 88 bytes: id, tenant (indexed, a tenant's rows
spread evenly over the keys), a, and a char(64). `cores = 1`, 16 sessions with no pause, named statements.

    get      a keyed read of every column but the vector        gate, warm and cold
    other    an UPDATE of `a` by key                            gate, warm and cold
    getv     a keyed read of every column
    vector   an UPDATE of `v` by key
    search   the 10 nearest of one tenant's 100 rows
    range    the 10 nearest of 1,000 rows with consecutive keys

    warm     the pool holds the volume, which is walked first. `other` runs 10 s at a checkpoint
             interval of 10 s, so its share of page images and checkpoints is in it, after 3 s untimed
             that pay the image each page owes since the mount
    cold     a pool of 512 frames and the data file's pages dropped from the system's cache while the
             cell runs. `get` and `other` visit blocks of 64 keys, each session its own sixteenth of them in
             a shuffled round, so that a leaf is not in the pool in either place: `reads` is near 1 in both
    tight    a pool of 4,096 frames and uniform keys: the leaves of `t_out` fit and those of `t_in` do
             not at any N here. The worst a pool's size can make of it; described, not in the gate

The log is on tmpfs, the data file under --workdir (`DEV-TMPFS`). A place has a server of its own; the two
take turns to be first. The last round is read under ASH at 10 Hz and is in no median.

    type_ac_001_s4.py --bin BIN --workdir D --out F.json [--rounds 2] [--dims 64,128,256,384]
                     [--only 'warm other,cold get'] | --report F.json
"""
import argparse
import itertools
import json
import multiprocessing
import os
import random
import statistics
import struct
import sys
import threading
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import key_ab_001_close as ka  # noqa: E402
import kwp  # noqa: E402
import kwp_load_benchmark as loader  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
from plan_ae_001_arms import analyze, fetch  # noqa: E402

T_VECTOR, LOAD_PORT = 17, s1.PORT + 1
PLACES = ("in", "out")
SESSIONS, TENANTS, BLOCK = 16, 2000, 64
WARM = (("get", 1), ("getv", 1), ("search", 1.5), ("range", 1.5), ("other", 10), ("vector", 3))
COLD = (("get", 1.5), ("search", 2), ("other", 2))
STATES = {"warm": (262144, WARM, "checkpoint_interval_ms = 10000\n"), "cold": (512, COLD, ka.NO_CHECKPOINT),
          "tight": (4096, (("get", 1.5),), ka.NO_CHECKPOINT)}
GATE = [("warm", "get"), ("warm", "other"), ("cold", "get"), ("cold", "other")]


def sql(kind, t):
    near = " ORDER BY l2_distance(v, ?) LIMIT 10"
    return {"get": f"SELECT tenant, a, note FROM {t} WHERE id = ?", "getv": f"SELECT tenant, a, note, v FROM {t} WHERE id = ?",
            "other": f"UPDATE {t} SET a = ? WHERE id = ?", "vector": f"UPDATE {t} SET v = ? WHERE id = ?",
            "search": f"SELECT id FROM {t} WHERE tenant = ?" + near,
            "range": f"SELECT id FROM {t} WHERE id >= ? AND id <= ?" + near}[kind]


def vectors(n, seed, count):
    rng = random.Random(seed)
    return [struct.pack(f"<{n}f", *(rng.gauss(0, 1) for _ in range(n))) for _ in range(count)]


def load(port, t, n, rows):
    """The load stream, in transactions of 25,000 rows."""
    c = loader.KwpConnection("127.0.0.1", port)
    hello = struct.pack("<IHHQB", loader.KWP_MAGIC, 1, 1, loader.CAP_BULK_LOAD, 0)
    c.send(loader.frame(loader.C_HELLO, hello + loader.pstr("type_ac_001_s4")))
    if c.read_frame()[0] != loader.S_HELLO:
        raise SystemExit("load: no S_HELLO")
    pool, note, step = vectors(n, 1, 512), b"n" * 64, min(200, 200_000 // (4 * n + 120))
    for start in range(1, rows + 1, 25_000):
        end = min(rows + 1, start + 25_000)
        c.send(loader.frame(loader.C_LOAD_BEGIN, loader.pstr(t) + struct.pack("<HQ", 0, end - start)))
        kind, ready = c.read_frame()
        if kind != loader.S_LOAD_READY:
            raise SystemExit(f"load: frame {kind}")
        handle, window = struct.unpack_from("<QH", ready)
        sent = acked = 0
        for at in range(start, end, step):
            ids = range(at, min(end, at + step))
            body = b"".join(struct.pack("<iqiqiqi", 8, i, 8, i % TENANTS, 8, 0, 64) + note + struct.pack("<i", 4 * n)
                            + pool[i * 7 % 512] for i in ids)
            while sent - acked >= window:
                loader._read_ack(c, handle)
                acked += 1
            c.send(loader.frame(loader.C_LOAD_CHUNK, struct.pack("<QIHH", handle, sent, len(ids), len(ids)) + body))
            sent += 1
        while acked < sent:
            loader._read_ack(c, handle)
            acked += 1
        c.send(loader.frame(loader.C_LOAD_END))
        if c.read_frame()[0] != loader.S_COMPLETE:
            raise SystemExit("load: no S_COMPLETE")
    c.close()


def volume(args, n, out):
    """One N's volume, made under a work directory of this run's own and stopped cleanly."""
    def build(conn):
        ctx, kids = multiprocessing.get_context("fork"), []
        for p, place in (("in", "IN ROW"), ("out", "OUT OF ROW")):
            conn.execute(f"CREATE TABLE t_{p} (id int64 PRIMARY KEY, tenant int64, a int64, note char(64), "
                         f"v vector({n}) {place}) BTREE")
            conn.execute(f"CREATE INDEX t_{p}_tenant ON t_{p} (tenant)")
            kids.append(ctx.Process(target=load, args=(LOAD_PORT, f"t_{p}", n, args.rows)))
            kids[-1].start()
        for k in kids:
            k.join()
            if k.exitcode:
                raise SystemExit("the load failed")
        q = "'[" + ",".join(["0.5"] * n) + "]'"
        row = {"part": "shape", "config": f"N {n}", "arm": "-"}
        for p in PLACES:
            row[p] = {"rows": str(fetch(conn, f"SELECT COUNT(*) FROM t_{p}")[0][0]),
                      "leaves": str(fetch(conn, f"SELECT leaves FROM sys.relation_stats WHERE name = 't_{p}'")[0][0]),
                      "columns": [" ".join(map(str, r)) for r in fetch(conn, f"DESCRIBE t_{p}")],
                      # ANALYZE takes no statement the query layer answers, so the read under each search is shown
                      "search": analyze(conn, f"SELECT id, v FROM t_{p} WHERE tenant = 7 LIMIT 100000")[-4:],
                      "range": analyze(conn, f"SELECT id, v FROM t_{p} WHERE id >= 1 AND id <= 1000")[-4:]}
        ids = [[str(r[0]) for r in fetch(conn, sql("search", f"t_{p}").replace("?", "7", 1).replace("?", q))] for p in PLACES]
        if ids[0] != ids[1] or len(ids[0]) != 10:
            raise SystemExit(f"the two places answer one search differently: {ids}")
        out.append(row)
    base = f"{args.workdir}/n{n}"
    s = s1.Server(args.bin, None, base, 4, 262144, f"kwp_port = {LOAD_PORT}\n", new=False)
    try:
        build(s.conn)
    finally:
        s.stop(keep=True)
    return base


def keys(state, kind, k, rows, rng):
    """One session's keys without end."""
    if state != "cold" or kind not in ("get", "other"):
        while True:
            yield rng.randint(1, rows)
    # No block is two sessions': one that came upon another's leaves would hit the pool, run faster and stay
    # with it, and only where a block is one leaf. Nor a block's edges, whose leaf its neighbour may share.
    blocks = list(range(rows // BLOCK))
    random.Random(7).shuffle(blocks)
    for block in itertools.cycle(blocks[k::SESSIONS]):
        yield block * BLOCK + rng.randint(BLOCK // 4 + 1, 3 * BLOCK // 4)


def session(state, kind, place, n, k, rows, seconds, gate, pipe):
    os.sched_setaffinity(0, {8 + k % 16})
    rng, conn = random.Random(k), kwp.Connection("127.0.0.1", s1.PORT, timeout=60)
    conn.prepare("s", sql(kind, f"t_{place}"))
    pool = vectors(n, 100 + k, 16) if kind in ("vector", "search", "range") else None
    i64, want = struct.Struct("<q").pack, 10 if kind in ("search", "range") else 1
    lats, source = [], keys(state, kind, k, rows, rng)
    gate.wait()
    start = time.perf_counter()
    for key in source:
        if kind in ("get", "getv"):
            values = ((kwp.T_INT64, i64(key)),)
        elif kind == "other":
            values = ((kwp.T_INT64, i64(len(lats))), (kwp.T_INT64, i64(key)))
        elif kind == "vector":
            values = ((T_VECTOR, pool[key % 16]), (kwp.T_INT64, i64(key)))
        elif kind == "search":
            values = ((kwp.T_INT64, i64(key % TENANTS)), (T_VECTOR, pool[key % 16]))
        else:
            first = min(key, rows - 999)
            values = ((kwp.T_INT64, i64(first)), (kwp.T_INT64, i64(first + 999)), (T_VECTOR, pool[key % 16]))
        w = kwp._Writer().s("q").s("s").u16(len(values))
        for oid, raw in values:
            w.u32(oid).u32(n if oid == T_VECTOR else 0).u32(len(raw)).raw(raw)
        sent = (kwp.frame(kwp.C_BIND, w.take()) + kwp.frame(kwp.C_EXECUTE, kwp._Writer().s("q").u32(0).take())
                + kwp.frame(kwp.C_CLOSE, kwp._Writer().u8(2).s("q").take()) + kwp.frame(kwp.C_SYNC))
        at = time.perf_counter()
        if at - start >= seconds:
            break
        conn.sock.sendall(sent)
        ka.answer(conn, want)
        lats.append(time.perf_counter() - at)
    pipe.send((time.perf_counter() - start, lats))
    conn.close()


def forget(path, stop):
    """Drops the data file's clean pages from the system's cache until told to stop."""
    fd = os.open(path, os.O_RDONLY)
    while True:
        os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
        if stop.wait(0.02):
            break
    os.close(fd)


def meta(conn):
    return {str(r[1]): int(r[2]) for r in fetch(conn, "SELECT * FROM sys.meta")
            if str(r[1]) in ("wal_append_lsn", "pages_allocated")}


def cell(s, state, kind, place, n, rows, seconds, last):
    ctx, kids = multiprocessing.get_context("fork"), []
    gate, was, before = ctx.Barrier(SESSIONS + 1), meta(s.conn), ka.sampled(s.conn) if last else None
    for k in range(SESSIONS):
        here, there = ctx.Pipe(False)
        p = ctx.Process(target=session, args=(state, kind, place, n, k, rows, seconds, gate, there), daemon=True)
        p.start()
        there.close()
        kids.append((p, here))
    gate.wait(60)
    cpu, io, held = dk_close.cpu_ns(s.proc.pid), s1.io_of(s.proc.pid), ka.cpu0()
    time.sleep(seconds * 0.8)  # the sessions' own window, its end left out
    full = ka.cpu0()
    got = [here.recv() for _, here in kids]
    cpu, now = dk_close.cpu_ns(s.proc.pid) - cpu, s1.io_of(s.proc.pid)
    for p, _ in kids:
        p.join()
    lats = [x for _, xs in got for x in xs]
    ops, wall, end = len(lats), statistics.mean(g[0] for g in got), meta(s.conn)
    row = {"tps": ops / wall, "ops": ops, "busy": (full[1] - held[1]) / (full[0] - held[0]), "cpu_us_op": cpu / 1e3 / ops,
           "read_op": (now["read_bytes"] - io["read_bytes"]) / 8192 / ops,
           "log_op": (end["wal_append_lsn"] - was["wal_append_lsn"]) / ops,
           "grown": end["pages_allocated"] - was["pages_allocated"], "lat": s1.dist(lats)}
    if last:
        row["waits"] = ka.sampled(s.conn, before)
    return row


def run(args, out):
    dims = [int(x) for x in args.dims.split(",")]
    bases = {n: volume(args, n, out) for n in dims}
    for r in range(args.rounds + 1):
        for i, n in enumerate(dims):
            for state, (frames, kinds, extra) in STATES.items():
                kinds = [k for k in kinds if not args.only or f"{state} {k[0]}" in args.only.split(",")]
                if not kinds:
                    continue
                for place in PLACES[::-1] if (r + i) % 2 else PLACES:
                    was, last = s1.host(), r == args.rounds
                    with ka.server(args, "A", bases[n], 1, frames, extra) as s:
                        stop, dropper = threading.Event(), None
                        if state == "warm":
                            fetch(s.conn, f"SELECT COUNT(*) FROM t_{place} WHERE a = -1")
                            fetch(s.conn, f"SELECT COUNT(*) FROM t_{place} WHERE v = '[" + ",".join(["0.5"] * n) + "]'")
                            fetch(s.conn, f"SELECT COUNT(*) FROM t_{place} WHERE tenant >= 0")
                        else:
                            dropper = threading.Thread(target=forget, args=(f"{args.workdir}/run/kds.db", stop))
                            dropper.start()
                        try:
                            for kind, seconds in kinds:
                                if (state, kind) == ("warm", "other"):  # every leaf's first image since the mount
                                    cell(s, state, kind, place, n, args.rows, 3, False)
                                out.append({"part": "cell", "round": r, "sampled": last, "N": n, "arm": place, "state": state,
                                            "config": f"N {n} {state} {kind}", "kind": kind, "host": was,
                                            **cell(s, state, kind, place, n, args.rows, seconds, last)})
                                ka.save(args, out)
                        finally:
                            stop.set()
                            if dropper:
                                dropper.join()


def report(paths):
    rows = [{**r, "round": (i, r.get("round"))} for i, path in enumerate(paths) for r in json.load(open(path))]
    for r in rows:
        if r["part"] == "shape":
            print(r["config"], {p: (r[p]["rows"], r[p]["leaves"]) for p in PLACES})
    cells = [r for r in rows if r["part"] == "cell"]
    dims, held = sorted({r["N"] for r in cells}), {}
    for state, (_, kinds, _) in STATES.items():
        for kind in [k for k, _ in kinds if any((r["state"], r["kind"]) == (state, k) for r in cells)]:
            gate = (state, kind) in GATE
            print(f"\n{state} {kind}{'   GATE' if gate else ''}")
            for n in dims:
                mine = [r for r in cells if (r["N"], r["state"], r["kind"]) == (n, state, kind)]
                if not mine:
                    continue
                if all(r["sampled"] for r in mine):
                    raise SystemExit("no timed round in this file")
                timed = {p: {r["round"]: r for r in mine if r["arm"] == p and not r["sampled"]} for p in PLACES}
                pairs = [timed["in"][i]["tps"] / timed["out"][i]["tps"] for i in timed["in"] if i in timed["out"]]
                ratio = statistics.median(pairs)
                if gate:
                    held[n] = held.get(n, True) and ratio >= 0.9
                print(f"  N {n:3}  in/out {ratio:5.3f} ({min(pairs):.3f} to {max(pairs):.3f})"
                      + ("" if not gate else "  holds" if ratio >= 0.9 else "  FAILS"))
                for p in PLACES:
                    mid = lambda f: statistics.median(f(r) for r in timed[p].values())
                    lat = "/".join(f"{mid(lambda r: r['lat'][q]):,.0f}" for q in ("p0", "p25", "p50", "p95", "p99", "p99.9"))
                    asleep = next((r for r in mine if r["arm"] == p and r["sampled"]), None)
                    line = (f"        {p:3} {mid(lambda r: r['tps']):10,.0f} tps  us {lat}  cpu {mid(lambda r: r['cpu_us_op']):7.2f} us"
                            f"  busy {mid(lambda r: r['busy']):.2f}  reads {mid(lambda r: r['read_op']):6.2f}"
                            f"  log {mid(lambda r: r['log_op']):7,.0f} B  grown {mid(lambda r: r['grown']):,.0f}")
                    if asleep:
                        w = asleep["waits"]
                        line += f"  | sampled {asleep['tps']:,.0f} tps, " + ", ".join(
                            f"{e} {100 * c / max(1, w['samples']):.0f} %" for e, c in list(w["ash"].items())[:3])
                    print(line)
    best = 0
    for n in dims:
        if not held[n]:
            break
        best = n
    print(f"\nthe largest N at which it and every smaller one holds all four gate cells: {best or 'none'}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for a in ("bin", "workdir", "out"):
        p.add_argument("--" + a)
    p.add_argument("--report", nargs="+", help="one run's file, or several read as one")
    p.add_argument("--rounds", type=int, default=2)
    p.add_argument("--rows", type=int, default=200_000)
    p.add_argument("--only", help="cells by name, as 'warm other,cold get'; all of them otherwise")
    p.add_argument("--dims", default="64,128,256,384")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    os.makedirs(args.workdir)
    args.a = args.b = args.bin
    run(args, [])


if __name__ == "__main__":
    main()
