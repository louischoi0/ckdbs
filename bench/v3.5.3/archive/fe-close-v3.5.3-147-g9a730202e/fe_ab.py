#!/usr/bin/env python3
"""Wrapper over tools/db_close.py (unmodified): adds the shape update-walk
(UPDATE t SET v = ? WHERE w = ?, w not indexed, so the row walk judges every row)
and starts every server under `taskset -c 0-7`."""
import sys, os, random, subprocess
TOOLS = sys.argv.pop(1)
sys.path.insert(0, TOOLS)
import db_s0_premise as P
import db_close as D
orig = P.workload
def workload(shape, rows, a):
    if shape == "update-walk":
        def setup(c):
            P.load(c, "t", rows, "id int64, v int64, w int64", lambda i: f"({i}, {i}, {i})")
        def make(tid):
            rnd = random.Random(4000 + tid)
            return (lambda c: c.query(f"UPDATE t SET v = {rnd.randint(1, 10**9)} "
                                      f"WHERE w = {rnd.randint(1, rows)}")), "UPDATED 1"
        return setup, "UPDATE t SET v", make
    return orig(shape, rows, a)
P.workload = workload
realpopen = subprocess.Popen
class SP:
    def __call__(self, args, *k, **kw):
        if isinstance(args, list) and args and args[0].endswith(("kds_server-A", "kds_server-B")):
            args = ["taskset", "-c", "0-7"] + args
        return realpopen(args, *k, **kw)
D.subprocess = type("M", (), {"Popen": SP(), "__getattr__": lambda s, n: getattr(subprocess, n)})()
D.main()
