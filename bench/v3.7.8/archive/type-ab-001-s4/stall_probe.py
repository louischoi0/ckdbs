#!/usr/bin/env python3
"""What a reader on the conversion's core waits for: `h4_rate.py`'s relation and
reader (no writer), the log on the device given, `sys.ash` at 100 ms, over the
spilling conversion and, on a fresh server, a whole-relation UPDATE.

  stall_probe.py BIN WORK WAL
"""
import collections
import multiprocessing as mp
import os
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import h4_rate as h  # noqa: E402

mp.set_start_method("fork")
binary, work, wal = sys.argv[1:4]
for sql in ("ALTER TABLE t ALTER COLUMN pad TYPE varchar(16)", "UPDATE t SET b = 5",
            "UPDATE t SET s = 'a value of more than sixty-one bytes, so that it leaves the row for the var-heap'"):
    for d in (work, wal):
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    conf = os.path.join(work, "kds.conf")
    with open(conf, "w") as f:
        f.write(f"port = {h.PORT}\nlisten_address = 127.0.0.1\nbuffer_pool_frames = 131072\ncores = 1\n"
                f"durability = group\nwal_dir = {wal}\nash_interval_ms = 100\n")
    with open(os.path.join(work, "server.out"), "w") as log:
        p = subprocess.Popen(["taskset", "-c", "2", binary, os.path.join(work, "h.db"), "--config", conf,
                              "--log-dir", work], stdout=log, stderr=log)
    for _ in range(200):
        try:
            c = h.connect()
            break
        except OSError:
            time.sleep(0.05)
    c.execute("CREATE TABLE t (id int64, a int64, b int64, pad char(100), d decimal(10,2), s varchar) BTREE SPARE 2")
    for at in range(0, 400000, 500):
        c.execute("INSERT INTO t VALUES " + ", ".join(
            f"({i}, {i % 7}, 'a pad longer than thirteen bytes', '{i % 1000}.25', '{i}')" for i in range(at, at + 500)))
    before = collections.Counter(map(tuple, (map(bytes, r) for r in c.execute("SELECT state, event FROM sys.ash")[1])))
    stop, out = mp.Event(), mp.Queue()
    q = mp.Process(target=h.loop, args=("SELECT b FROM t WHERE id = 99", stop, out))
    q.start()
    time.sleep(0.5)
    t = time.perf_counter()
    try:
        c.execute(sql)
        said = "ok"
    except h.kwp.KwpError as e:
        said = str(e)[:200]
    took = time.perf_counter() - t
    stop.set()
    got = out.get()
    q.join()
    after = collections.Counter(map(tuple, (map(bytes, r) for r in c.execute("SELECT state, event FROM sys.ash")[1])))
    print(sql[:60], said, f"{took:.2f} s; reader's longest (ms, began at ms):",
          [(round(d * 1e3), round((at - t) * 1e3)) for d, at in sorted(got["slow"], reverse=True)[:3]])
    print("   ash:", {b" / ".join(k).decode(errors="replace"): n for k, n in (after - before).most_common(8)}, flush=True)
    c.close()
    p.terminate()
    p.wait(120)
    for d in (work, wal):
        shutil.rmtree(d, ignore_errors=True)
