#!/usr/bin/env python3
"""H6 on a real reactor: does a `WARM` make a core wait for the device?

A blocking page read is `pread64`, a read that may be refused `preadv2` with
RWF_NOWAIT; a thread that makes the second is a reactor. `strace` counts both by
thread while warms of cold keys run, alone and past the budget and the ring, on
each backend, then while one cold `UPDATE` runs: the control, which must show one.

    h6.py <kds_server copy> <port> <workdir with ae.db> [thread|ring]
"""
import collections
import os
import random
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
from ba_census import Kds  # noqa: E402
from bb_overhead_benchmark import meta_all  # noqa: E402
from bl_mixed import must  # noqa: E402
from dt_s0_premise import drop_cache, server_pid  # noqa: E402

binary, port, wd = sys.argv[1], int(sys.argv[2]), sys.argv[3]
data, rng = os.path.join(wd, "ae.db"), random.Random(4)


def traced(pid, tag, what):
    path = os.path.join(wd, f"h6-{tag}.strace")
    tr = subprocess.Popen(["strace", "-f", "-e", "trace=pread64,preadv2", "-o", path, "-p", str(pid)],
                          stderr=subprocess.PIPE, text=True)
    tr.stderr.readline()
    time.sleep(0.5)
    what()
    time.sleep(1.5)
    tr.terminate()
    tr.wait()
    calls = collections.Counter()
    for line in open(path):
        if m := re.match(r"(\d+) +(pread64|preadv2)\(", line):
            calls[m.group(1), m.group(2)] += 1
            if "EAGAIN" in line:
                calls[m.group(1), "refused"] += 1
    os.remove(path)
    return calls


def keys(n):
    return ", ".join(map(str, rng.sample(range(1000, 900_000), n)))


for backend in sys.argv[4:] or ("thread", "ring"):
    drop_cache(data)
    conf = os.path.join(wd, f"h6-{backend}.conf")
    with open(conf, "w") as f:
        f.write(f"data_file = {data}\nport = {port}\ncores = 4\ndurability = relaxed\ndisk_queue = {backend}\n"
                f"buffer_pool_frames = 16384\nlog_file = h6-{backend}.log\nlog_dir = {wd}\nlog_level = warn\n")
    proc = subprocess.Popen([binary, "--config", conf])
    for _ in range(300):
        try:
            be = Kds(port)
            break
        except OSError:
            time.sleep(0.1)
    pid = server_pid(conf)
    many = [Kds(port) for _ in range(16)]
    must(be, "UPDATE ae_big SET c0 = c0 WHERE id = 1")

    def alone():
        for _ in range(30):
            must(be, f"WARM ae_big WHERE id IN ({keys(8)})")
            time.sleep(0.02)

    def flood():
        for _ in range(20):
            for one in many:
                must(one, f"WARM ae_big WHERE id IN ({keys(128)})")

    reactors = set()
    for tag, what in (("alone", alone), ("flood", flood),
                      ("control", lambda: [must(be, f"UPDATE ae_big SET c0 = c0 WHERE id IN ({keys(8)})")
                                           for _ in range(5)])):
        m0, calls = meta_all(be.conn), traced(pid, f"{backend}-{tag}", what)
        m1 = meta_all(be.conn)
        reactors |= {t for t, c in calls if c == "preadv2"}
        d = {k: m1[k] - m0.get(k, 0) for k in m1 if k.startswith("warm_") and m1[k] != m0.get(k, 0)}
        print(f"{m1.get('disk_queue_backend', backend)} {tag}: on reactors "
              f"pread64={sum(n for (t, c), n in calls.items() if c == 'pread64' and t in reactors)} "
              f"preadv2={sum(n for (t, c), n in calls.items() if c == 'preadv2')} "
              f"refused={sum(n for (t, c), n in calls.items() if c == 'refused')}; off them "
              f"pread64={sum(n for (t, c), n in calls.items() if c == 'pread64' and t not in reactors)}; {d}",
              flush=True)
    try:
        be.conn.send_command("STOP")
    except ConnectionError:  # its answer may be the closed connection
        pass
    proc.wait(60)
