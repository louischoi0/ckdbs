#!/usr/bin/env python3
"""probe.py <port> <tools>: prepare a point read, run it, show compile_us."""
import struct
import sys

sys.path.insert(0, sys.argv[2])
import kwp  # noqa: E402

c = kwp.Connection("127.0.0.1", int(sys.argv[1]))
c.execute("CREATE TABLE p (id int64, a int64)")
for i in range(1, 20):
    c.execute(f"INSERT INTO p VALUES ({i}, {i})")
c.prepare("q", "SELECT * FROM p WHERE id = ?")
for i in range(2000):
    c.execute(None, [(kwp.T_INT64, 0, struct.pack("<q", 1 + i % 19))], statement="q")
f, rows, _, _ = c.execute("SELECT calls, compile_us, cpu_us, shape_text FROM sys.statement_stats WHERE calls >= 1000")
for r in rows:
    print([x.decode() if x is not None else None for x in r])
