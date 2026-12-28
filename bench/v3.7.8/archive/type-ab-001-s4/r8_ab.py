#!/usr/bin/env python3
"""TYPE-AB-001's close, R8: what a relation that is not altered pays.

TYPE-AA-001-S6's rig and arguments (`../type-aa-001-s6/r9_ab.py`) with cells on
the paths this order changed: a NULL a row encodes (`EncodeColumn` asks the
column's flag before its bit), a join's descriptor test over two decimals
(`SameDescriptor`), and an assertion's key, coerced by the statement's schema.
"""
import contextlib
import multiprocessing as mp
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../type-aa-001-s6"))
import r9_ab  # noqa: E402

ab = r9_ab.ab
KEPT = ("point int", "index + residual", "join", "group by", "update int", "update varchar",
        "insert int", "insert varchar")
ROWS = 20_000
ab.CELLS = {c: ab.CELLS[c] for c in KEPT} | {
    "join decimal": lambda r: f"SELECT e.id FROM d JOIN e ON d.a = e.a WHERE d.id = {r.randint(1, ROWS)}",
    "insert nullable": lambda r: f"INSERT INTO i4 VALUES ({r.choice(('NULL', '7'))}, {r.randint(1, 99)}, NULL)",
    "insert asserted": lambda r: f"INSERT INTO q VALUES ('{r.randint(1, 200)}.50', {r.randint(1, 9)})",
    "update asserted": lambda r: f"UPDATE q SET v = {r.randint(1, 9)} WHERE id = {r.randint(1, 1000)}",
}
base = ab.server


@contextlib.contextmanager
def server(*args, **kw):
    with base(*args, **kw) as (p, c):
        for t in "de":
            c.execute(f"CREATE TABLE {t} (id int64, a decimal(10,2)) BTREE")
            for at in range(0, ROWS, 500):
                c.execute(f"INSERT INTO {t} VALUES " + ", ".join(f"('{i}.25')" for i in range(at, at + 500)))
        c.execute("CREATE INDEX e_by_a ON e (a)")
        c.execute("CREATE TABLE i4 (id int64, a int64 NULL, k int64, b int64 NULL) BTREE")
        c.execute("CREATE TABLE q (id int64, b decimal(10,2), v int64) BTREE")
        c.execute("CREATE ASSERTION cap ON q GROUP BY (b) CHECK SUM(v) <= 1000000000")
        c.execute("INSERT INTO q VALUES " + ", ".join(f"('{i % 200 + 1}.50', 1)" for i in range(1000)))
        yield p, c


ab.server = server

if __name__ == "__main__":
    mp.set_start_method("fork")
    r9_ab.main()
