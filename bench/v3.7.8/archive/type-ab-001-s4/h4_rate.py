#!/usr/bin/env python3
"""TYPE-AB-001's close, H4: how long a conversion runs, and what waits for it.

  h4_rate.py --binary BIN --work DIR --wal DIR --out OUT.json [--reps 3] [--rows 400000,1600000]

A fresh server a run (`cores = 1`, one CPU), a relation of FA's `purge_cols`
shape (an int64 key, two int64, a char(100), two slots) with a decimal and a
varchar beside them, then one conversion timed at its client and the purge of
the column it left. Meanwhile one writer updates a row of the relation and one
reader reads it, each in a closed loop: kept for each are the statements answered
and refused, and, of those over 0.5 ms that ended after the ALTER was sent, the three
longest with when each began.
"""
import argparse
import hashlib
import json
import multiprocessing as mp
import os
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
import kwp  # noqa: E402

PORT = 16392
CASES = {
    "int64 to int32": ("a", "int32"),
    "decimal(10,2) to decimal(38,4)": ("d", "decimal(38,4)"),
    "int64 to varchar(16), inline": ("a", "varchar(16)"),
    "varchar to int64": ("s", "int64"),
    "char(100) to varchar(16), spilled": ("pad", "varchar(16)"),
}


def connect():
    return kwp.Connection("127.0.0.1", PORT, timeout=600)


def loop(sql, stop, out):
    os.sched_setaffinity(0, set(range(6, os.cpu_count())))
    c, slow, done, refused = connect(), [], 0, []
    while not stop.is_set():
        t = time.perf_counter()
        try:
            c.execute(sql)
            done += 1
        except kwp.KwpError as e:
            refused.append(str(e)[:120])
        if time.perf_counter() - t > 0.0005:
            slow.append((time.perf_counter() - t, t))
    out.put({"done": done, "slow": slow, "refused": len(refused), "first": refused[:1]})


def run(a, rows, column, target):
    for d in (a.work, a.wal):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    conf = os.path.join(a.work, "kds.conf")
    with open(conf, "w") as f:
        f.write(f"port = {PORT}\nlisten_address = 127.0.0.1\nbuffer_pool_frames = 131072\ncores = 1\n"
                f"durability = group\nwal_dir = {a.wal}\n")
    with open(os.path.join(a.work, "server.out"), "w") as log:
        p = subprocess.Popen(["taskset", "-c", "2", a.binary, os.path.join(a.work, "h.db"), "--config", conf,
                              "--log-dir", a.work], stdout=log, stderr=log)
    try:
        for _ in range(200):
            try:
                c = connect()
                break
            except OSError:
                time.sleep(0.05)
        c.execute("CREATE TABLE t (id int64, a int64, b int64, pad char(100), d decimal(10,2), s varchar) BTREE SPARE 2")
        for at in range(0, rows, 500):
            c.execute("INSERT INTO t VALUES " + ", ".join(
                f"({i}, {i % 7}, 'a pad longer than thirteen bytes', '{i % 1000}.25', '{i}')"
                for i in range(at, at + 500)))
        stop, wrote, read = mp.Event(), mp.Queue(), mp.Queue()
        beside = [mp.Process(target=loop, args=("UPDATE t SET b = 1 WHERE id = 77", stop, wrote)),
                  mp.Process(target=loop, args=("SELECT b FROM t WHERE id = 99", stop, read))]
        for q in beside:
            q.start()
        time.sleep(0.5)
        t = time.perf_counter()
        c.execute(f"ALTER TABLE t ALTER COLUMN {column} TYPE {target}")
        took = time.perf_counter() - t
        time.sleep(0.2)
        stop.set()
        got = {"writer": wrote.get(), "reader": read.get()}
        for q in beside:
            q.join()
        for side in got.values():  # (how long, when it began after the ALTER was sent), in ms
            during = sorted((x for x in side.pop("slow") if x[0] + x[1] > t), reverse=True)[:3]
            side["longest"] = [[round(d * 1e3, 2), round((at - t) * 1e3, 1)] for d, at in during]
        count = int.from_bytes(c.execute(f"SELECT COUNT({column}) FROM t")[1][0][0], "little")
        assert count == rows, count
        t = time.perf_counter()
        c.execute("PURGE DROPPED COLUMNS FROM t")
        purge = time.perf_counter() - t
        c.close()
        return {"rows": rows, "convert_s": round(took, 4), "rows_per_s": round(rows / took),
                "purge_s": round(purge, 4), **got}
    finally:
        p.terminate()
        p.wait(120)
        shutil.rmtree(a.wal, ignore_errors=True)
        shutil.rmtree(a.work, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser()
    for o in ("--binary", "--work", "--wal", "--out"):
        ap.add_argument(o, required=True)
    ap.add_argument("--reps", type=int, default=3)
    ap.add_argument("--rows", default="400000")
    ap.add_argument("--cases", help="a comma-separated list of the cases' numbers, from 0")
    a = ap.parse_args()
    cases = list(CASES)
    if a.cases:
        cases = [cases[int(i)] for i in a.cases.split(",")]
    doc = {"args": vars(a), "sha256": hashlib.sha256(open(a.binary, "rb").read()).hexdigest(), "runs": []}
    for rep in range(a.reps):
        for rows in map(int, a.rows.split(",")):
            for case in cases:
                got = run(a, rows, *CASES[case])
                doc["runs"].append({"rep": rep, "case": case, "loadavg": open("/proc/loadavg").read().strip(), **got})
                with open(a.out, "w") as f:
                    json.dump(doc, f, indent=1)
                print(time.strftime("%H:%M:%S", time.gmtime()), rep, case, got, flush=True)


if __name__ == "__main__":
    main()
