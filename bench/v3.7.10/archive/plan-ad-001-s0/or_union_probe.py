#!/usr/bin/env python3
"""PLAN-AD-001's probe: an OR across columns beside its branches asked alone.

  or_union_probe.py --server <kds_server copy> --dir <new disk directory>
                    [--port N] [--rows 200000] [--reps 7]

Starts the server on a fresh data file under --dir (PLAN-AC-001-S0's rig,
`plan-ac-001-s0/where_normal_probe.py`), loads `t` (index on v, index on w),
the ten-row btree `s` and the ten-row heap `h`, then prints:

  cost     each OR and each of its branches: the client's median, min and max
           (ms), the rows, and `ANALYZE`'s step lines (a SELECT's only)
  answers  what each form answers on `s` and `h` - rows, plan, or refusal

S3 runs the same file on the closing build. Writes nothing outside --dir.
"""
import argparse
import os
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../plan-ac-001-s0"))
from where_normal_probe import answer, start, steps, timed  # noqa: E402


def load(c, rows):
    # t is (id issued 1.., v = i, w = i * 7 % rows, k = i % 100, n).
    c.execute("CREATE TABLE t (id int64, v int64, w int64, k int64, n int64) BTREE")
    c.execute("CREATE INDEX t_by_v ON t (v)")
    c.execute("CREATE INDEX t_by_w ON t (w)")
    for a in range(0, rows, 500):
        c.execute("INSERT INTO t VALUES " + ", ".join(
            f"({i}, {i * 7 % rows}, {i % 100}, 0)" for i in range(a + 1, a + 501)))
    c.execute("CREATE TABLE u (id int64, tv int64) BTREE")
    c.execute("INSERT INTO u VALUES " + ", ".join(f"({i})" for i in range(1, 101)))
    for name, form in (("s", "BTREE"), ("h", "HEAP")):
        c.execute(f"CREATE TABLE {name} (id int64 PRIMARY KEY, v int64, w int64) {form}")
        c.execute(f"CREATE INDEX {name}_by_v ON {name} (v)")
        c.execute(f"CREATE INDEX {name}_by_w ON {name} (w)")
        c.execute(f"INSERT INTO {name} (id, v, w) VALUES " + ", ".join(
            f"({i}, {i * 10}, {i % 3})" for i in range(1, 11)))


S = "SELECT id FROM t WHERE "
J = "SELECT t.id, u.id FROM t JOIN u ON u.id = t.k WHERE "
W = "UPDATE t SET n = 1 WHERE "

# the OR as written, and its branches (each alone)
COST = [
    (S + "{}", ["v = 5000", "id = 7"]),
    (S + "{}", ["v = 5000", "w = 5000"]),
    (S + "{}", ["v IN (5000, 5001, 5002)", "id = 7"]),
    (S + "{}", ["v BETWEEN 5000 AND 5010", "id BETWEEN 7 AND 17"]),
    (S + "{}", ["(v = 5000 AND k = 0)", "id = 7"]),
    (S + "{}", ["v = 5000", "k = 5"]),
    (S + "{}", ["v > 0", "id = 7"]),
    (S + "{}", ["v BETWEEN 1 AND 2000", "w BETWEEN 1 AND 2000"]),
    (S + "{}", ["v BETWEEN 1 AND 20000", "w BETWEEN 1 AND 20000"]),
    (S + "{} LIMIT 1", ["v BETWEEN 1 AND 20000", "id = 7"]),
    (S + "{} LIMIT 1", ["v = 199999", "w = 199999"]),
    (S + "{} ORDER BY id DESC LIMIT 1", ["v = 199999", "id = 7"]),
    (J + "{}", ["t.v = 5000", "t.id = 7"]),
    (W + "{}", ["v = 5000", "id = 7"]),
    (S + "{} FOR UPDATE", ["v = 5000", "id = 7"]),
]


def answers(t):
    q = f"SELECT id FROM {t} WHERE "
    either = q + "v = 50 OR id = 7"
    return [
        ("as written", either),
        ("every row, walked", f"SELECT id FROM {t}"),
        ("its order asked", either + " ORDER BY id"),
        ("its reverse", either + " ORDER BY id DESC LIMIT 5"),
        ("a list beside a key", "ANALYZE " + q + "v IN (10, 20) OR id = 7"),
        ("a group in a branch", "ANALYZE " + q + "(v = 10 AND (w = 1 OR w = 2)) OR id = 7"),
        ("one OR in another", "ANALYZE " + q + "v = 10 OR (w = 1 OR id = 7)"),
        ("a plain index's plan", "ANALYZE " + q + "v = 50"),
        ("pinned to any index", either + f" PLAN STRICT (ACCESS {t} INDEX)"),
        ("pinned to one index", either + f" PLAN STRICT (ACCESS {t} INDEX {t}_by_v)"),
        ("pinned to a form", either + f" PLAN STRICT (ACCESS {t} INDEX (PROBE))"),
        ("pinned to the key", either + f" PLAN STRICT (ACCESS {t} TUPLE_KEY)"),
        ("pinned to the walk", either + f" PLAN STRICT (ACCESS {t} SCAN)"),
        ("no index admitted", either + f" PLAN STRICT (ACCESS {t} NOT INDEX)"),
        ("any index, one column", q + f"v = 50 PLAN STRICT (ACCESS {t} INDEX)"),
        ("advised", "ADVISE PLAN FOR " + either),
        ("a template", f"CREATE TEMPLATE o_{t} (a int64, b int64) AS " + q +
         "v = $a OR id = $b; END"),
        ("its stored plan", f"SELECT name, plans FROM sys.templates WHERE name = 'o_{t}'"),
        ("its call", f"CALL o_{t} (50, 7)"),
        ("its call, a key that is none", f"CALL o_{t} (50, -7)"),
        # A key deleted and placed again: does its index hold two entries of it?
        ("key 3 deleted", f"DELETE FROM {t} WHERE id = 3"),
        ("key 3 again", f"INSERT INTO {t} (id, v, w) VALUES (3, 30, 0)"),
        ("by its index", q + "v = 30"),
        ("its entries", "ANALYZE " + q + "v = 30"),
        ("the walk's order", f"SELECT id FROM {t}"),
        ("an index range's order", q + "v BETWEEN 10 AND 100"),
        # A key of the index that left and came back.
        ("v moved", f"UPDATE {t} SET v = 51 WHERE id = 5"),
        ("v back", f"UPDATE {t} SET v = 50 WHERE id = 5"),
        ("its entries", "ANALYZE " + q + "v = 50"),
        ("indexes' use", f"SELECT * FROM sys.indexes WHERE name = '{t}_by_v'"),
    ]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--server", required=True)
    ap.add_argument("--dir", required=True)
    ap.add_argument("--port", type=int, default=15989)
    ap.add_argument("--rows", type=int, default=200000)
    ap.add_argument("--reps", type=int, default=7)
    a = ap.parse_args()
    p, c = start(a.server, a.dir, a.port)
    try:
        print("loadavg", open("/proc/loadavg").read().strip())
        began = time.time()
        load(c, a.rows)
        print(f"loaded {a.rows} rows in {time.time() - began:.1f} s\n\n== cost ==")
        for form, branches in COST:
            for label, where in [("OR", " OR ".join(branches))] + [("branch", b) for b in branches]:
                sql = form.format(where)
                claims = sql.endswith("FOR UPDATE")  # refused outside a transaction
                if claims:
                    c.execute("BEGIN")
                timed(c, sql, 1)  # warm
                print(f"{label:<7}{sql}\n          ", timed(c, sql, a.reps))
                if claims:
                    c.execute("COMMIT")
                for line in [] if claims else steps(c, sql):
                    print("              ", line)
        for t in ("s", "h"):
            print(f"\n== answers, {t} ==")
            for label, sql in answers(t):
                print(f"{label}\n   {sql}\n   -> {answer(c, sql)}")
        print("\nloadavg", open("/proc/loadavg").read().strip())
        c.close()
    finally:
        p.terminate()
        p.wait(60)


if __name__ == "__main__":
    main()
