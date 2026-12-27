#!/usr/bin/env python3
"""TYPE-AA-001-S0's probe for Q11: what a value of many var-heap pages would
cost, read off the engine as it stands.

  long_value_probe.py --server <kds_server copy> --dir <new disk directory> [--reps 7]

A value past one page is refused today, so a value of N chunks is stood in for
by one INSERT of N rows, each holding one spilled value that fills a var-heap
page: the same page appends, log records and page reads a chunk chain would
make, plus N tuples (priced by the `inline` row). Three tables:

  write      one autocommit INSERT of N values: client ms, and log bytes
             (wal_durable_lsn's delta) over the values' bytes
  read       a SELECT of the N values by tuple key range, warm, beside the
             same range without the column
  transport  a statement carrying one literal of B bytes that is refused for
             its size: frame, lex, parse and refusal, no storage

Reads and writes no repository file.
"""
import argparse
import os
import re
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
import kwp  # noqa: E402

VALUE = 8136  # a chunk's bytes were its link 8 of the page's 8144


def start(server, directory, port):
    os.makedirs(directory)
    conf = os.path.join(directory, "kds.conf")
    with open(conf, "w") as f:
        f.write(f"port = {port}\nlisten_address = 127.0.0.1\nbuffer_pool_frames = 65536\ncores = 2\n")
    out = open(os.path.join(directory, "server.out"), "w")
    p = subprocess.Popen([server, os.path.join(directory, "p.db"), "--config", conf,
                          "--log-dir", directory], stdout=out, stderr=out)
    for _ in range(200):
        try:
            return p, kwp.Connection("127.0.0.1", port, timeout=300)
        except OSError:
            if p.poll() is not None:
                sys.exit("the server stopped; see " + out.name)
            time.sleep(0.1)
    sys.exit("the server did not answer")


def lsn(c):
    fields, rows, _, _ = c.execute("SHOW META")
    text = " ".join(kwp.render_value(f, r) or "" for row in rows for f, r in zip(fields, row))
    m = re.search(r"wal_durable_lsn\D+(\d+)", text)
    if m is None:
        sys.exit("no wal_durable_lsn in SHOW META")
    return int(m.group(1))


def timed(f):
    t = time.perf_counter()
    out = f()
    return (time.perf_counter() - t) * 1000, out


def spread(ms):
    return f"{statistics.median(ms):9.3f} ms ({min(ms):.3f} to {max(ms):.3f})"


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--server", required=True)
    a.add_argument("--dir", required=True)
    a.add_argument("--port", type=int, default=25471)
    a.add_argument("--reps", type=int, default=7)
    a = a.parse_args()
    print(time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime()))
    print("compile and ctest processes:",
          subprocess.run("pgrep -c -x 'cc1plus|cmake|ctest'", shell=True,
                         capture_output=True, text=True).stdout.strip())
    print("loadavg", open("/proc/loadavg").read().strip())
    p, c = start(a.server, a.dir, a.port)
    try:
        c.execute("CREATE TABLE t (id int64, v varchar) BTREE")
        c.execute("CREATE TABLE s (id int64, v varchar) BTREE")
        big = "x" * VALUE
        print("\n== write: one autocommit INSERT of N values ==")
        next_id = {"t": 1, "s": 1}
        ranges = {}
        for n in (1, 2, 8, 32, 129, 516, 2063):
            for table, value in (("s", "x" * 40), ("t", big)):
                # max_insert_rows is 1024: the largest N is split and summed.
                per = min(n, 1000)
                ms, logged = [], []
                for _ in range(a.reps):
                    first, left, total, before = next_id[table], n, 0.0, lsn(c)
                    while left > 0:
                        k = min(per, left)
                        sql = f"INSERT INTO {table} VALUES " + ", ".join([f"('{value}')"] * k)
                        d, _ = timed(lambda: c.execute(sql))
                        total += d
                        left -= k
                    next_id[table] += n
                    ranges[table, n] = (first, first + n - 1)
                    ms.append(total)
                    logged.append(lsn(c) - before)
                name = "inline" if table == "s" else "spilled"
                bytes_in = n * len(value)
                print(f"  N {n:5d} {name:8s}{spread(ms)}  log {statistics.median(logged) / 1024:10.1f} KiB,"
                      f" {statistics.median(logged) / bytes_in:6.2f} x the values")
        print("\n== read: the N values, warm ==")
        for n in (1, 8, 129, 516, 2063):
            first, last = ranges["t", n]
            row = []
            for columns in ("id, v", "id"):
                sql = f"SELECT {columns} FROM t WHERE id >= {first} AND id <= {last}"
                got = c.execute(sql)[1]
                if len(got) != n:
                    sys.exit(f"read {len(got)} rows of {n}")
                row.append(spread([timed(lambda: c.execute(sql))[0] for _ in range(a.reps)]))
            print(f"  N {n:5d} with v {row[0]}   without {row[1]}")
        print("\n== transport: one literal of B bytes, refused for its size ==")
        for b in (8145, 1 << 20, 2 << 20, 8 << 20, 15 << 20):
            sql = "INSERT INTO t VALUES ('" + "x" * b + "')"
            ms, said = [], ""
            for _ in range(a.reps):
                def run():
                    try:
                        c.execute(sql)
                        return "admitted"
                    except kwp.KwpError as e:
                        return str(e)
                d, said = timed(run)
                ms.append(d)
            print(f"  B {b:9d} {spread(ms)}  {said[:110]}")
    finally:
        p.terminate()
        p.wait(timeout=60)


if __name__ == "__main__":
    main()
