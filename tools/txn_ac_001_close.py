#!/usr/bin/env python3
"""TXN-AC-001's close: what the milestone costs a client that never asks for an
advisory lock, and what one key contended by many sessions reads.

    oltpc    H4: the archive's C01 and C02 as `key_ab_001_close.py` cuts them, the
             opening commit (`A`, and `A2` the same file) against the closing one
             (`B`). Both open one loaded volume: no format moved. `--templates off`
             sends each statement by itself, the path the milestone touches most.
    quiet    H4's second half, on `B`: one session's transactions that lock and read,
             and the log's end, its syncs and its group commits before and after.
    contend  `B` alone, `cores = 4`. A transaction reads a row, works for `hold` ms
             and writes the row it read plus one, so a lost update shows in the sum.
             `none`      a row a session, no lock: the control
             `own`       an advisory key and a row a session
             `advisory`  one key and one row for all, READ COMMITTED
             `advisory-rr`  the same under REPEATABLE READ
             `row`       one row for all, SELECT ... FOR UPDATE and no advisory key
             A refused transaction is rolled back and run again after 0 to 10 ms.
             `whole` is from its first BEGIN to its COMMIT, every attempt included, and
             `dropped` the age of one still refused when the cell ended: `whole` alone
             flatters a short bound. `ask` is a granted ask's; `held` runs from the row's
             read to the COMMIT's answer. A lock's shapes send one statement more than
             `none` and `row`, whose wait ends at the 1 s fault net and not at a setting.

The log is on tmpfs (`DEV-TMPFS`). The last round is read under ASH at 10 Hz and
is reported apart.

    txn_ac_001_close.py --a BIN --b BIN --oltpc BIN --workdir D --out F.json
                        --only oltpc|quiet|contend [--rounds N] [--templates off]
    txn_ac_001_close.py --report F.json
"""
import argparse
import collections
import json
import multiprocessing
import os
import random
import re
import statistics
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import key_ab_001_close as ka  # noqa: E402
import kwp  # noqa: E402
import plan_ae_002_s1 as s1  # noqa: E402
from plan_ae_001_arms import fetch  # noqa: E402

SHAPES = ("none", "own", "advisory", "advisory-rr", "row")
# shape, hold ms, the ask's bound ms (None: the statement names none), sessions, seconds
CELLS = ([(shape, 0, None, n, 3) for n in (1, 2, 8, 32) for shape in SHAPES]
         + [(shape, 50, bound, n, 10) for n in (2, 8, 32)
            for shape, bound in (("advisory", 200), ("advisory", None), ("advisory", 10000), ("row", None))])
SHARED = 33  # the row and the key every session meets on; a session's own is 1 to 32


def name(c):
    shape, hold, bound, n, _ = c
    return f"{shape} hold={hold} bound={'net' if shape == 'row' else bound or 'default'} n={n}"


def table(args):
    def build(conn, _):
        conn.execute("CREATE TABLE c (id int64 PRIMARY KEY, n int64) BTREE")
        ka.fill(conn, "c", [(i, 0) for i in range(1, SHARED + 1)])
    return ka.make(args, "B", "contend", build)


def session(c, k, gate, pipe):
    shape, hold, bound, _, seconds = c
    os.sched_setaffinity(0, {8 + k % 16})
    rng, conn = random.Random(k), s1.Client(s1.PORT)
    row = k + 1 if shape in ("none", "own") else SHARED
    begin = "BEGIN ISOLATION LEVEL REPEATABLE READ" if shape == "advisory-rr" else "BEGIN"
    lock = f"LOCK ADVISORY 7, {row}" + (f" WAIT {bound} MS" if bound else "")
    read = f"SELECT n FROM c WHERE id = {row}" + (" FOR UPDATE" if shape == "row" else "")
    whole, asks, held, dropped, refused = [], [], [], [], collections.Counter()

    def attempt():
        conn.execute(begin)
        asked = time.perf_counter()
        if shape not in ("none", "row"):
            conn.execute(lock)
            asks.append(time.perf_counter() - asked)
        got = conn.execute(read)
        if shape == "row":
            asks.append(time.perf_counter() - asked)
        granted = time.perf_counter()
        n = int(kwp.render_value(got[0][0], got[1][0][0]))
        if hold:
            time.sleep(hold / 1e3)
        conn.execute(f"UPDATE c SET n = {n + 1} WHERE id = {row}")
        conn.execute("COMMIT")
        held.append(time.perf_counter() - granted)

    gate.wait()
    start = time.perf_counter()
    while (first := time.perf_counter()) - start < seconds:
        while True:
            try:
                attempt()
                whole.append(time.perf_counter() - first)
                break
            except kwp.KwpError as e:
                refused[re.sub(r"transaction \d+", "transaction N", e.as_reply_line())[:90]] += 1
                conn.execute("ROLLBACK")
                if time.perf_counter() - start >= seconds:
                    dropped.append(time.perf_counter() - first)
                    break
                time.sleep(rng.random() / 100)
    pipe.send((time.perf_counter() - start, whole, asks, held, dict(refused), dropped))
    conn.close()


def contended(s, c):
    ctx = multiprocessing.get_context("fork")
    total = lambda: sum(int(r[0]) for r in fetch(s.conn, "SELECT n FROM c"))
    gate, kids, was = ctx.Barrier(c[3] + 1), [], total()
    for k in range(c[3]):
        here, there = ctx.Pipe(False)
        p = ctx.Process(target=session, args=(c, k, gate, there), daemon=True)
        p.start()
        there.close()
        kids.append((p, here))
    gate.wait(60)
    cpu, at = dk_close.cpu_ns(s.proc.pid), time.perf_counter()
    got = [here.recv() for _, here in kids]
    cpu, wall = dk_close.cpu_ns(s.proc.pid) - cpu, time.perf_counter() - at
    for p, _ in kids:
        p.join()
    done = [len(g[1]) for g in got]
    n, refused = sum(done), collections.Counter()
    for g in got:
        refused.update(g[4])
    flat = lambda i: s1.dist([x for g in got for x in g[i]])
    return {"tps": n / wall, "done": n, "lost": n - (total() - was), "refused": dict(refused), "fewest": min(done),
            "most": max(done), "cpu_us_op": cpu / 1e3 / max(n, 1), "whole": flat(1), "ask": flat(2), "held": flat(3), "dropped": flat(5)}


def contend(args, out):
    base = table(args)
    for r in range(args.rounds + 1):
        last, cells, seen = r == args.rounds, CELLS if r % 2 == 0 else CELLS[::-1], {}
        with ka.server(args, "B", base, 4, 65536, ka.NO_CHECKPOINT) as s:
            for c in cells:
                was, before = s1.host(), ka.sampled(s.conn) if last else None
                row = {"part": "contend", "round": r, "sampled": last, "arm": "B", "config": name(c), "host": was, **contended(s, (*c[:4], c[4] * args.cut))}
                if last:
                    row |= ka.sampled(s.conn, before)
                    ends = [(int(core), int(seq), f"{unit}/{outcome}") for core, seq, unit, outcome in
                            fetch(s.conn, "SELECT core, seq, unit, outcome FROM sys.lock_waits")]  # a ring a core
                    row["lock_waits"] = dict(collections.Counter(what for core, seq, what in ends if seq > seen.get(core, 0)))
                    seen = {core: max(seq for c2, seq, _ in ends if c2 == core) for core in {e[0] for e in ends}}
                out.append(row)
                ka.save(args, out)


def quiet(args, out):
    log = lambda conn: {r[1]: int(r[2]) for r in fetch(conn, "SELECT * FROM sys.meta")
                        if r[1] in ("wal_append_lsn", "wal_syncs", "wal_group_commits")}
    with ka.server(args, "B", table(args), 1, 65536, ka.NO_CHECKPOINT) as s:
        for level in ("READ COMMITTED", "REPEATABLE READ"):
            for what in ("read", "lock, read", "lock, read, write"):
                was, lats = log(s.conn), []
                for _ in range(2000):
                    at = time.perf_counter()
                    s.conn.execute(f"BEGIN ISOLATION LEVEL {level}")
                    if what != "read":
                        s.conn.execute(f"LOCK ADVISORY 7, {SHARED}")
                    s.conn.execute(f"SELECT n FROM c WHERE id = {SHARED}")
                    if what == "lock, read, write":
                        s.conn.execute(f"UPDATE c SET n = n + 1 WHERE id = {SHARED}")
                    s.conn.execute("COMMIT")
                    lats.append(time.perf_counter() - at)
                now = log(s.conn)
                out.append({"part": "quiet", "arm": "B", "config": f"{level}: {what}", "transactions": 2000,
                            **{k: now[k] - was[k] for k in was}, "whole": s1.dist(lats)})
                ka.save(args, out)


def report(path):
    rows = json.load(open(path))
    if any(r["part"] == "oltpc" for r in rows):
        for c in dict.fromkeys(r["config"] for r in rows if r["part"] == "oltpc"):
            ka.compare([r for r in rows if r["part"] == "oltpc" and r["config"] == c], c, ka.outside)
    for r in rows:
        if r["part"] == "quiet":
            print({k: v for k, v in r.items() if k != "part"})
        if r["part"] == "waits":
            print("\nwaits", r["arm"], r["config"], "samples", r["samples"],
                  [(e, round(100 * n / r["samples"], 1)) for e, n in list(r["ash"].items())[:5]])
            print("  a transaction, us:", [(k, round(v[1] / r["ops"], 1)) for k, v in
                                           sorted(r["waits"].items(), key=lambda x: -x[1][1])[:7]])
    contend_rows = [r for r in rows if r["part"] == "contend"]
    for c in dict.fromkeys(r["config"] for r in contend_rows):
        mine = [r for r in contend_rows if r["config"] == c]
        timed = [r for r in mine if not r["sampled"]] or mine
        mid = lambda f: statistics.median(f(r) for r in timed)
        ms = lambda k: " ".join(f"{p} {mid(lambda r: r[k][p] or 0) / 1e3:.3f}" for p in ("p0", "p25", "p50", "p95", "p99"))
        print(f"\n{c}\n  tps {[round(r['tps'], 1) for r in mine]} (the last sampled) lost {[r['lost'] for r in mine]}"
              f" refused {[sum(r['refused'].values()) for r in mine]} of {[r['done'] for r in mine]}"
              f" fewest/most {[(r['fewest'], r['most']) for r in mine]} cpu us/op {mid(lambda r: r['cpu_us_op']):.0f}")
        print(f"  ms: whole {ms('whole')} | ask {ms('ask')} | held {ms('held')}")
        print("  dropped at the end, n and p50 ms:", [(r["dropped"]["n"], (r["dropped"]["p50"] or 0) / 1e3) for r in mine])
        why = collections.Counter()
        for r in mine:
            why.update(r["refused"])
        if why:
            print("  ", dict(why))
        for r in mine:
            if r["sampled"]:
                print("   ash", r["samples"], [(e, round(100 * n / max(1, r["samples"]), 1)) for e, n in list(r["ash"].items())[:4]],
                      "lock_waits", r["lock_waits"], "waits us/op",
                      [(k, v[0], round(v[1] / max(1, r["done"]), 1)) for k, v in sorted(r["waits"].items(), key=lambda x: -x[1][1])[:4]])


def main():
    p = argparse.ArgumentParser()
    for a in ("a", "b", "oltpc", "workdir", "out", "only", "report"):
        p.add_argument("--" + a)
    p.add_argument("--rounds", type=int, default=6)
    p.add_argument("--cut", type=float, default=1, help="a smoke: the contended cells' seconds times this")
    p.add_argument("--measure", type=int, default=10)
    p.add_argument("--templates", default="mixed")
    p.add_argument("--scenarios", default="C01,C02")
    args = p.parse_args()
    if args.report:
        return report(args.report)
    os.makedirs(args.workdir, exist_ok=True)
    make = ka.make
    ka.make = lambda args, arm, what, build: make(args, "A" if args.only == "oltpc" else arm, what, build)
    out = []
    {"oltpc": ka.oltpc, "quiet": quiet, "contend": contend}[args.only](args, out)


if __name__ == "__main__":
    main()
