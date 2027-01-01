#!/usr/bin/env python3
"""TYPE-AC-001-S0, H5: what the statements a vector is bound in cost today.

  statement_probe.py --server <kds_server copy> --dir <new disk directory>
                     [--wal <new directory>] [--port P]

No vector type exists, so a value of 4N bytes stands for one of N float32,
bound into a prepared statement two ways:

  bytes    a `varchar` parameter, carried as its bytes, into varchar(16)
  literal  a `bytea` parameter, carried as its literal (8N hexadecimal
           digits), into bytea(16)

Each line: client p50 and p99 (this client's own work in both) and the
server's CPU a statement, the idle server's taken out. `search` reads the
spilled values of 100 and 1,000 rows of one tenant by an index, with no
distance computed: the floor of the statement a bound query vector is in.
"""
import argparse
import os
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
import kwp  # noqa: E402

VARCHAR, BYTEA = 9, 16
HZ = os.sysconf("SC_CLK_TCK")


def cpu(pid):
    f = open(f"/proc/{pid}/stat").read().rsplit(")", 1)[1].split()
    return (int(f[11]) + int(f[12])) / HZ


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--server", required=True)
    a.add_argument("--dir", required=True)
    a.add_argument("--wal")
    a.add_argument("--port", type=int, default=25483)
    a = a.parse_args()
    os.makedirs(a.dir)
    conf = os.path.join(a.dir, "kds.conf")
    with open(conf, "w") as f:
        f.write(f"port = {a.port}\nlisten_address = 127.0.0.1\nbuffer_pool_frames = 65536\ncores = 1\n")
        if a.wal:
            os.makedirs(a.wal)
            f.write(f"wal_dir = {a.wal}\n")
    out = open(os.path.join(a.dir, "server.out"), "w")
    p = subprocess.Popen([a.server, os.path.join(a.dir, "p.db"), "--config", conf, "--log-dir", a.dir],
                         stdout=out, stderr=out)
    c = None
    for _ in range(200):
        try:
            c = kwp.Connection("127.0.0.1", a.port, timeout=300)
            break
        except OSError:
            if p.poll() is not None:
                sys.exit("the server stopped; see " + out.name)
            time.sleep(0.1)
    try:
        print(time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime()), "log on", a.wal or a.dir)
        print("loadavg", open("/proc/loadavg").read().strip())
        t0, c0 = time.perf_counter(), cpu(p.pid)
        time.sleep(2)
        idle = (cpu(p.pid) - c0) / (time.perf_counter() - t0)
        print(f"idle server {idle * 100:.1f} % of a CPU")

        def run(label, name, binds, reps):
            lat = []
            t0, c0 = time.perf_counter(), cpu(p.pid)
            for i in range(reps):
                params = binds(i)
                t = time.perf_counter()
                c.execute_prepared(name, params)
                lat.append((time.perf_counter() - t) * 1e6)
            wall = time.perf_counter() - t0
            used = (cpu(p.pid) - c0 - idle * wall) / reps * 1e6
            lat.sort()
            print(f"  {label:34s} p50 {lat[reps // 2]:8.1f} us  p99 {lat[reps * 99 // 100]:8.1f} us  "
                  f"server CPU {used:7.1f} us", flush=True)

        i64 = kwp.Connection.int64
        for n in (128, 768, 4096):
            print(f"\n== N {n}, a value of {4 * n} bytes ==")
            # No zero byte, as few float32 elements have one, and no quote.
            value = bytes(0x80 + (i * 37) % 0x7f for i in range(4 * n))
            for kind, oid, col in (("bytes", VARCHAR, "varchar(16)"), ("literal", BYTEA, "bytea(16)")):
                t = f"t_{kind}_{n}"
                c.execute(f"CREATE TABLE {t} (id int64, tenant int64, v {col}) BTREE")
                c.execute(f"CREATE INDEX {t}_i ON {t} (tenant)")
                c.prepare(f"ins_{t}", f"INSERT INTO {t} VALUES (?, ?)")
                c.prepare(f"upd_{t}", f"UPDATE {t} SET v = ? WHERE id = ?")
                c.prepare(f"get_{t}", f"SELECT id, tenant FROM {t} WHERE id = ?")
                c.prepare(f"sea_{t}", f"SELECT id, v FROM {t} WHERE tenant = ?")
                v = (oid, 0, value)
                # tenant 1 holds 100 rows, tenant 2 1,000, tenant 3 the rest
                run(f"insert, {kind}", f"ins_{t}",
                    lambda i: [i64(1 if i < 100 else 2 if i < 1100 else 3), v], 3000)
                run(f"update, {kind}", f"upd_{t}", lambda i: [v, i64(1 + i % 1000)], 2000)
                if kind == "bytes":
                    run("keyed read, no value", f"get_{t}", lambda i: [i64(1 + i % 1000)], 3000)
                    run("search, 100 rows", f"sea_{t}", lambda i: [i64(1)], 300)
                    run("search, 1,000 rows", f"sea_{t}", lambda i: [i64(2)], 100)
        print("loadavg", open("/proc/loadavg").read().strip())
    finally:
        p.terminate()
        p.wait(timeout=60)


if __name__ == "__main__":
    main()
