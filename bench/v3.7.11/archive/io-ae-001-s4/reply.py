#!/usr/bin/env python3
"""Where a `WARM`'s reply goes: its service time by K and by what its keys cost.

`none`: ids no row can have, let go at the bind - parse, compile and reply only.
`resident`: pages in the pool. `cold`: pages the device answers. Beside each, a
`SELECT id` of the same keys but for `cold`.

    reply.py <kds_server copy> <port> <workdir with ae.db>
"""
import os
import random
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
from ba_census import Kds  # noqa: E402
from bl_mixed import must  # noqa: E402
from dt_s0_premise import drop_cache  # noqa: E402

binary, port, wd = sys.argv[1], int(sys.argv[2]), sys.argv[3]
data, rng = os.path.join(wd, "ae.db"), random.Random(9)
drop_cache(data)
conf = os.path.join(wd, "reply.conf")
with open(conf, "w") as f:
    f.write(f"data_file = {data}\nport = {port}\ncores = 1\ndurability = relaxed\n"
            f"buffer_pool_frames = 16384\nlog_file = reply.log\nlog_dir = {wd}\nlog_level = warn\n"
            "reactor_cpus = 1\n")
proc = subprocess.Popen([binary, "--config", conf])
for _ in range(300):
    try:
        be = Kds(port)
        break
    except OSError:
        time.sleep(0.1)
must(be, "SELECT COUNT(*) FROM ae_big WHERE id <= 700")
where = {"none": lambda k: [(1 << 52) + i for i in range(k)],
         "resident": lambda k: rng.sample(range(1, 700), k),
         "cold": lambda k: rng.sample(range(1000, 900_000), k)}
for k in (1, 8, 64):
    for what, draw in where.items():
        for verb in ("WARM", "SELECT id FROM")[:1 if what == "cold" else 2]:
            took = []
            for _ in range(200):
                sql = f"{verb} ae_big WHERE id IN ({', '.join(map(str, draw(k)))})"
                t0 = time.perf_counter()
                must(be, sql)
                took.append((time.perf_counter() - t0) * 1e6)
                time.sleep(0.003 if what == "cold" else 0.0005)
            print(f"K={k} {what} {verb.split()[0]}: p25={statistics.quantiles(took)[0]:.0f} "
                  f"p50={statistics.median(took):.0f} us", flush=True)
# The rig's own intervals: 3.7 ms at K = 8, 29 ms at K = 64.
for k in (8, 64):
    for what in ("none", "cold"):
        for idle in (0.0037, 0.029):
            took = []
            for _ in range(60):
                sql = f"WARM ae_big WHERE id IN ({', '.join(map(str, where[what](k)))})"
                time.sleep(idle)
                t0 = time.perf_counter()
                must(be, sql)
                took.append((time.perf_counter() - t0) * 1e6)
            print(f"K={k} {what} WARM after {idle * 1000:.1f} ms idle: p25={statistics.quantiles(took)[0]:.0f} "
                  f"p50={statistics.median(took):.0f} us", flush=True)
try:
    be.conn.send_command("STOP")
except ConnectionError:
    pass
proc.wait(60)
