#!/usr/bin/env python3
"""PLAN-AF-001-S0: what a search by distance costs, and what it costs the session beside it.

One binary, `cores = 1`. For each N a btree `d` of 200,000 rows: id, tenant (indexed), a, a char(64) and
`v vector(N)`, out of its row as a bare declaration is. Tenants of 100, 1,000, 10,000 and 100,000 rows, each
scattered over the keys. A statement reads one tenant:

    search   the 10 nearest by cosine_distance to a bound vector: the query layer's
    dist     the same rows by the native chain, the distance of each vector to itself compared with 3: the
             fetch, the distance and the yields of the chain, with no sort and no row let out. The nearest thing to
             the native form that can be run before it is built
    seen     the same, `(v IS NULL OR a = 5)`: the fetch, and no element looked at. Not `v = ?`, whose parse of a bound
             vector is a cost a statement of the size of the distances of a few hundred rows
    filter   the same, `(a IS NULL OR a = 5)`: no vector is read. Not `a = 5`, which the scan kernel refuses on the
             page, before the copy and the decode that `seen` and `dist` pay

    alone    one session with no pause: throughput, latency, CPU and device reads a statement
    beside   that session resting as long as its last statement took, and a point read of a resident row of
             another relation sent 200 times a second, timed from the instant it was due. Not faster: one
             session gets one answer a slice or two of 2 ms, and would queue behind itself, as it still does in a slow cold cell
    warm     the pool holds the volume, which is walked first
    cold     a pool of 512 frames, the data file's pages dropped from the system's cache every 20 ms

Nothing is written in a timed cell; the log is on tmpfs, the data file under --workdir (`DEV-TMPFS`). The last
round is read under ASH at 10 Hz and is in no median. `peak` is the most memory the server held over what it held
after the walk, read on a server of its own; `perf` samples its CPU over `dist`, and over `search` at N 768.

    plan_af_001_s0.py --bin BIN --workdir D --out F.json [--rounds 2] [--dims 384,768,1536] | --report F.json
"""
import argparse
import collections
import multiprocessing
import json
import os
import random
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
import kwp_load_benchmark as loader  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
import type_ac_001_s4 as s4  # noqa: E402
from plan_ae_001_arms import analyze, fetch  # noqa: E402

ROWS, LOAD_PORT = 200_000, s1.PORT + 1
# rows a tenant: the first tenant's number, how many such tenants
TENANTS = {100: (1000, 300), 1000: (100, 30), 10_000: (10, 4), 100_000: (1, 1)}
WHERE = " FROM d WHERE tenant = ?"
SQL = {"search": "SELECT id, cosine_distance(v, ?) AS far" + WHERE + " ORDER BY far LIMIT 10",
       "dist": "SELECT id" + WHERE + " AND cosine_distance(v, v) > 3", "seen": "SELECT id" + WHERE + " AND (v IS NULL OR a = 5)",
       "filter": "SELECT id" + WHERE + " AND (a IS NULL OR a = 5)"}
QUIET = ka.NO_CHECKPOINT + "statistics_update = manual\n"  # nothing of the engine's own in a quiet gap
FRAMES = {"warm": 262144, "cold": 512}
i64 = struct.Struct("<q").pack


def tenants():
    out = [first + k for size, (first, many) in TENANTS.items() for k in range(many) for _ in range(size)]
    random.Random(5).shuffle(out)
    return out


def load(n):
    """The load stream, in transactions of 25,000 rows."""
    c = loader.KwpConnection("127.0.0.1", LOAD_PORT)
    c.send(loader.frame(loader.C_HELLO, struct.pack("<IHHQB", loader.KWP_MAGIC, 1, 1, loader.CAP_BULK_LOAD, 0)
                        + loader.pstr("plan_af_001_s0")))
    if c.read_frame()[0] != loader.S_HELLO:
        raise SystemExit("load: no S_HELLO")
    pool, of, step = s4.vectors(n, 1, 2048), tenants(), 200_000 // (4 * n + 120)
    for start in range(1, ROWS + 1, 25_000):
        end = min(ROWS + 1, start + 25_000)
        c.send(loader.frame(loader.C_LOAD_BEGIN, loader.pstr("d") + struct.pack("<HQ", 0, end - start)))
        kind, ready = c.read_frame()
        if kind != loader.S_LOAD_READY:
            raise SystemExit(f"load: frame {kind}")
        handle, window = struct.unpack_from("<QH", ready)
        sent = acked = 0
        for at in range(start, end, step):
            ids = range(at, min(end, at + step))
            body = b"".join(struct.pack("<iqiqiqi", 8, i, 8, of[i - 1], 8, 0, 64) + b"n" * 64 + struct.pack("<i", 4 * n)
                            + pool[i * 7 % 2048] for i in ids)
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
    base = f"{args.workdir}/n{n}"
    s = s1.Server(args.bin, None, base, 4, 262144, f"kwp_port = {LOAD_PORT}\n", new=False)
    try:
        s.conn.execute(f"CREATE TABLE d (id int64 PRIMARY KEY, tenant int64, a int64, note char(64), v vector({n})) BTREE")
        s.conn.execute("CREATE TABLE p (id int64 PRIMARY KEY, a int64) BTREE")
        ka.fill(s.conn, "p", [(i, i) for i in range(1, 101)])  # one leaf: more are evicted between two probes of a cold cell
        load(n)
        s.conn.execute("CREATE INDEX d_tenant ON d (tenant)")
        out.append({"part": "shape", "config": f"N {n}", "arm": "-", "N": n,
                    "rows": {str(t): str(fetch(s.conn, f"SELECT COUNT(*) FROM d WHERE tenant = {t}")[0][0]) for t, _ in TENANTS.values()},
                    "leaves": str(fetch(s.conn, "SELECT leaves FROM sys.relation_stats WHERE name = 'd'")[0][0]),
                    # ANALYZE takes no statement the layer answers
                    "plans": {k: analyze(s.conn, q.replace("?", "1000"))[-3:]
                              for k, q in SQL.items() if k != "search"}})
    finally:
        s.stop(keep=True)
    return base


def message(name, values, n):
    w = kwp._Writer().s("q").s(name).u16(len(values))
    for oid, raw in values:
        w.u32(oid).u32(n if oid == s4.T_VECTOR else 0).u32(len(raw)).raw(raw)
    return (kwp.frame(kwp.C_BIND, w.take()) + kwp.frame(kwp.C_EXECUTE, kwp._Writer().s("q").u32(0).take())
            + kwp.frame(kwp.C_CLOSE, kwp._Writer().u8(2).s("q").take()) + kwp.frame(kwp.C_SYNC))


def reader(n, kind, size, seconds, rests, gate, pipe, stop):
    """The session that reads tenants; at least one statement, and two under a probe."""
    os.sched_setaffinity(0, {8})
    conn, pool = kwp.Connection("127.0.0.1", s1.PORT, timeout=300), s4.vectors(n, 9, 16)
    conn.prepare("s", SQL[kind])
    (first, many), lats, k = TENANTS[size], [], 0
    gate.wait()
    start = time.perf_counter()
    while len(lats) < 1 + rests or time.perf_counter() - start < seconds:
        tenant, vector = (kwp.T_INT64, i64(first + k % many)), (s4.T_VECTOR, pool[k % 16])
        sent = message("s", (vector, tenant) if kind == "search" else (tenant,), n)
        at = time.perf_counter()
        conn.sock.sendall(sent)
        ka.answer(conn, 10 if kind == "search" else 0)
        lats.append(time.perf_counter() - at)
        k += 1
        if rests:
            time.sleep(lats[-1])
    wall = time.perf_counter() - start
    stop.set()
    pipe.send((wall, lats))
    conn.close()


def probe(gate, pipe, stop):
    """200 point reads a second, each timed from the instant it was due, whatever held up the one before."""
    os.sched_setaffinity(0, {10})
    conn, rng = kwp.Connection("127.0.0.1", s1.PORT, timeout=300), random.Random(3)
    conn.prepare("s", "SELECT a FROM p WHERE id = ?")
    for i in range(1, 101, 20):  # its page in the pool
        conn.sock.sendall(message("s", ((kwp.T_INT64, i64(i)),), 0))
        ka.answer(conn, 1)
    lats = []
    gate.wait()
    due = time.perf_counter()
    while not stop.is_set():
        while time.perf_counter() < due:
            pass
        conn.sock.sendall(message("s", ((kwp.T_INT64, i64(rng.randint(1, 100))),), 0))
        ka.answer(conn, 1)
        lats.append(time.perf_counter() - due)
        due += 0.005
    pipe.send(lats)
    conn.close()


def cell(s, n, kind, size, how, seconds, last):
    """`kind` None is the probe with nobody beside it."""
    ctx = multiprocessing.get_context("fork")
    roles, stop, before = [], ctx.Event(), ka.sampled(s.conn) if last else None
    gate = ctx.Barrier((kind is not None) + (how == "beside") + 1)
    for target, given in ((reader, (n, kind, size, seconds, how == "beside", gate)), (probe, (gate,))):
        if (target is reader and kind is None) or (target is probe and how != "beside"):
            continue
        here, there = ctx.Pipe(False)
        p = ctx.Process(target=target, args=(*given, there, stop), daemon=True)
        p.start()
        there.close()
        roles.append((target, p, here))
    gate.wait(60)
    cpu, io = dk_close.cpu_ns(s.proc.pid), s1.io_of(s.proc.pid)
    if kind is None:
        time.sleep(seconds)
        stop.set()
    got = {target: here.recv() for target, _, here in roles}
    cpu, now = dk_close.cpu_ns(s.proc.pid) - cpu, s1.io_of(s.proc.pid)
    for _, p, _ in roles:
        p.join()
    row = {}
    if kind is not None:
        wall, lats = got[reader]
        row = {"tps": len(lats) / wall, "ops": len(lats), "cpu_us_row": cpu / 1e3 / len(lats) / size,
               "read_row": (now["read_bytes"] - io["read_bytes"]) / 8192 / len(lats) / size, "lat": s1.dist(lats)}
    if how == "beside":
        row["probe"], row["probe_raw"] = s1.dist(list(got[probe])), [round(x, 7) for x in got[probe]]
    if last:
        row["waits"] = ka.sampled(s.conn, before)
    return row


def walk(s, n, index=True):
    fetch(s.conn, "SELECT COUNT(*) FROM d WHERE v = '[" + ",".join(["0.5"] * n) + "]'")
    for first, many in TENANTS.values() if index else ():  # by the index, whose pages a walk of the relation leaves out
        for tenant in range(first, first + many):
            fetch(s.conn, f"SELECT COUNT(*) FROM d WHERE tenant = {tenant}")
    fetch(s.conn, "SELECT COUNT(*) FROM p WHERE a >= 0")


def plan(state, n):
    """A state's cells: kind, rows a tenant, how, seconds."""
    for size in TENANTS:
        if state == "warm":
            yield from ((kind, size, "alone", 1) for kind in SQL)
            yield from ((kind, size, "beside", 2.5) for kind in ("search", "dist") + ("filter",) * (n == 768))
        else:
            yield from ((kind, size, how, 2.5 if how == "beside" else 1.5) for kind in ("search", "dist") for how in ("alone", "beside"))
    yield None, 0, "beside", 2.5


def run(args, out):
    dims = [int(x) for x in args.dims.split(",")]
    bases = {n: volume(args, n, out) for n in dims}
    for r in range(args.rounds + 1):
        for n in dims if r % 2 == 0 else dims[::-1]:
            for state, frames in FRAMES.items():
                was, last = s1.host(), r == args.rounds
                with ka.server(args, "A", bases[n], 1, frames, QUIET) as s:
                    stop, dropper = threading.Event(), None
                    if state == "warm":
                        walk(s, n)
                    else:
                        dropper = threading.Thread(target=s4.forget, args=(f"{args.workdir}/run/kds.db", stop))
                        dropper.start()
                    try:
                        for kind, size, how, seconds in plan(state, n):
                            out.append({"part": "cell", "round": r, "sampled": last, "N": n, "state": state, "arm": str(kind),
                                        "config": f"N {n} {state} {size} {how}", "size": size, "how": how, "host": was,
                                        **cell(s, n, kind, size, how, seconds, last)})
                            ka.save(args, out)
                    finally:
                        stop.set()
                        if dropper:
                            dropper.join()
    for n in dims:
        peaks(args, bases[n], n, out)
        perf(args, bases[n], n, out)


def peaks(args, base, n, out):
    def held(pid, what):
        return next(int(x.split()[1]) for x in open(f"/proc/{pid}/status") if x.startswith(what))
    for kind in ("search", "dist"):
        with ka.server(args, "A", base, 1, FRAMES["warm"], QUIET) as s:
            # Without the index: the freed heap of its walk would hide 5 MiB of a peak. Its pages are in the peak
            # instead, 3 MiB at 100,000 rows and nothing to speak of below
            walk(s, n, index=False)
            was = held(s.proc.pid, "VmRSS")
            for size in TENANTS:
                with open(f"/proc/{s.proc.pid}/clear_refs", "w") as f:
                    f.write("5")
                cell(s, n, kind, size, "alone", 0, False)
                out.append({"part": "peak", "config": f"N {n}", "arm": kind, "N": n, "size": size,
                            "mib": (held(s.proc.pid, "VmHWM") - was) / 1024})
            ka.save(args, out)


def perf(args, base, n, out, what=None):
    with ka.server(args, "A", base, 1, FRAMES["warm"], QUIET) as s:
        walk(s, n)
        # H3 asks `dist`'s samples at every N and size it is read at
        for kind, sizes in what or (("dist", (1000, 10_000, 100_000)),) + (("search", (1000, 10_000)),) * (n == 768):
            for size in sizes:
                data = f"{args.workdir}/perf-{kind}-{size}.data"
                p = subprocess.Popen(["perf", "record", "-q", "-F", "4999", "-g", "--call-graph", "fp", "-p", str(s.proc.pid), "-o", data,
                                      "--", "sleep", "2"], stderr=subprocess.DEVNULL)
                time.sleep(0.3)
                cell(s, n, kind, size, "alone", 2.2, False)
                p.wait()
                text = subprocess.run(["perf", "report", "-i", data, "--no-children", "-g", "none", "--stdio", "--percent-limit", "0.4",
                                       "-F", "overhead,sample,sym"], capture_output=True, text=True).stdout
                out.append({"part": "perf", "config": f"N {n} {size}", "arm": kind, "text": [x for x in text.split("\n") if "%" in x]})
                ka.save(args, out)


def report(path):
    rows = json.load(open(path))
    cells = [r for r in rows if r["part"] == "cell"]
    groups = collections.defaultdict(list)
    for r in cells:
        groups[r["state"], r["N"], r["how"], r["size"], r["arm"]].append(r)
    for r in rows:
        if r["part"] == "shape":
            print(r["config"], "rows", r["rows"], "leaves", r["leaves"])
            for k, v in r["plans"].items():
                print("   ", k, v)
    for state, n, how in sorted({k[:3] for k in groups}, reverse=True):
        print(f"\n{state} N {n} {how}")
        for (st, m, h, size, kind), got in groups.items():
            if (st, m, h) != (state, n, how):
                continue
            timed = [r for r in got if not r["sampled"]]
            mid = lambda f: statistics.median(f(r) for r in timed)
            lat = lambda of: "/".join(f"{mid(lambda r: r[of][q]):,.0f}" for q in ("p0", "p25", "p50", "p95", "p99", "p99.9"))
            line = f"  {size:7,} {kind:6}"
            if kind != "None":
                tps = [r["tps"] for r in timed]
                line += (f" {mid(lambda r: r['tps']):9,.2f} tps ({min(tps):,.2f} to {max(tps):,.2f}) us {lat('lat')}"
                         f"  a row {mid(lambda r: r['lat']['p50']) / size:7.3f} us, cpu {mid(lambda r: r['cpu_us_row']):6.3f} us,"
                         f" reads {mid(lambda r: r['read_row']):5.2f}")
            if how == "beside":
                pooled = s1.dist([x for r in timed for x in r["probe_raw"]])
                line += (f"  | probe us {'/'.join(f'{pooled[q]:,.0f}' for q in ('p0', 'p25', 'p50', 'p95', 'p99', 'p99.9'))}"
                         f" of {pooled['n']}, p99 by round ") + ", ".join(f"{r['probe']['p99']:,.0f}" for r in timed)
            print(line)
            for r in got:
                if r["sampled"]:
                    w = r["waits"]
                    top = sorted(w["waits"].items(), key=lambda x: -x[1][1])[:4]
                    print(f"            sampled {r.get('tps', 0):,.2f} tps; " + ", ".join(
                        f"{e} {100 * c / max(1, w['samples']):.0f} %" for e, c in list(w["ash"].items())[:3])
                        + "; " + ", ".join(f"{e} {c} in {us:,} us" for e, (c, us) in top))
    print()
    for r in rows:
        if r["part"] == "peak":
            print(f"peak {r['config']} {r['size']:7,} {r['arm']:6} {r['mib']:8.1f} MiB")
        if r["part"] == "perf":
            print(f"\nperf {r['config']} {r['arm']}\n" + "\n".join(r["text"][:28]))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for a in ("bin", "workdir", "out", "report"):
        p.add_argument("--" + a)
    p.add_argument("--rounds", type=int, default=2)
    p.add_argument("--dims", default="384,768,1536")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    os.makedirs(args.workdir)
    args.a = args.b = args.bin
    run(args, [])


if __name__ == "__main__":
    main()
