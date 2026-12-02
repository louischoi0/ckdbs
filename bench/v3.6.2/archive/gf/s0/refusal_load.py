#!/usr/bin/env python3
"""refusal_load.py <port> <tools-dir> <rows>

GF-S0, start one of refusal_repro.sh: one table and <rows> rows in batches of
100, so the instance's log passes the point a fresh start's log ends at. Prints
each reply's first line. The last loop was meant to print the WAL fields of
`sys.meta` and prints their names only (the split drops each value); kept as
it ran, and nothing in gf-s0-census.md rests on it.
"""
import sys

port, tools, rows = int(sys.argv[1]), sys.argv[2], int(sys.argv[3])
sys.path.insert(0, tools)
import ckdbs_cli  # noqa: E402

c = ckdbs_cli.ServerConnection("127.0.0.1", port, timeout=30.0)
print(c.send_command("CREATE TABLE gf_t (id int64 PRIMARY KEY, a int64, b int64)"))
refused = 0
first = ""
for base in range(1, rows + 1, 100):
    vals = ",".join("(%d,%d,%d)" % (i, i * 7, i * 11) for i in range(base, min(base + 100, rows + 1)))
    r = c.send_command("INSERT INTO gf_t (id, a, b) VALUES " + vals)
    if r.startswith("ERR"):
        refused += 1
        first = first or r
print("insert batches refused:", refused, first)
print(c.send_command("SELECT COUNT(*) FROM gf_t"))
meta = c.send_command("SELECT * FROM sys.meta")
for part in meta.replace("\\n", " ").replace(",", " ").split():
    if part.startswith(("wal_appended", "wal_durable", "wal_append_lsn", "wal_flushed", "wal_rolls", "wal_segments")):
        print(part)
c.close()
