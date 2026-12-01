#!/usr/bin/env python3
"""threads.py <pid>: every thread's name and CPU ticks (user, system) as JSON on stdout.

Two snapshots a known time apart give per-thread CPU over that time; the
clock tick is in the output (`hz`).
"""
import json, os, sys, time

pid = sys.argv[1]
out = {"t": time.time(), "hz": os.sysconf("SC_CLK_TCK"), "threads": {}}
base = f"/proc/{pid}/task"
for tid in os.listdir(base):
    try:
        with open(f"{base}/{tid}/stat") as f:
            stat = f.read()
    except OSError:
        continue  # the thread ended between the listing and the read
    # The name is in parentheses and may hold spaces; the fields after it are
    # state, ppid, ... with utime and stime the 12th and 13th after the name.
    name = stat[stat.index("(") + 1:stat.rindex(")")]
    rest = stat[stat.rindex(")") + 2:].split()
    out["threads"][tid] = {"name": name, "utime": int(rest[11]), "stime": int(rest[12]), "cpu": int(rest[36])}
json.dump(out, sys.stdout)
