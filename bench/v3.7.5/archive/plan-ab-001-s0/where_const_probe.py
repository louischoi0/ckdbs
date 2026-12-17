#!/usr/bin/env python3
"""PLAN-AB-001's probe: a WHERE's constant null test (C0) against the statement
written without it.

  where_const_probe.py --server <kds_server copy> --dir <disk directory> [--rows 200000] [--reps 7]
                       [--sort-max-rows N]

Starts the server on a fresh data file under --dir, loads `t` (index on v) and
`u`, then prints two tables:

  cost     each statement of the order's section 1.2 beside its C0-free form:
           the client's median, min and max (ms), and the rows examined and
           pages a run as `sys.statement_stats` counted them
  answers  what each form answers on a ten-row table - rows, or the refusal -
           for the questions S0 asks (Q4's order of evaluation, R2, templates,
           views, Cabins, catalog views)

S4 runs the same file on the folded build. Reads and writes no repository file.
"""
import argparse
import os
import statistics
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
import kwp  # noqa: E402

I = kwp.Connection.int64
NULL = (kwp.T_INT64, 0, None)


def start(server, directory, port, sort_max_rows):
    os.makedirs(directory)
    conf = os.path.join(directory, "kds.conf")
    with open(conf, "w") as f:
        f.write(f"port = {port}\nlisten_address = 127.0.0.1\nbuffer_pool_frames = 8192\ncores = 2\n")
        if sort_max_rows is not None:
            f.write(f"sort_max_rows = {sort_max_rows}\n")
    out = open(os.path.join(directory, "server.out"), "w")
    p = subprocess.Popen([server, os.path.join(directory, "p.db"), "--config", conf,
                          "--log-dir", directory], stdout=out, stderr=out)
    for _ in range(200):
        try:
            return p, kwp.Connection("127.0.0.1", port, timeout=300)
        except OSError:
            if p.poll() is not None:
                sys.exit("the server stopped; see " + out.name)
            time.sleep(0.1)
    sys.exit("the server did not answer")


def load(c, rows):
    # Each VALUES row omits the tuple key, which the engine issues (1, 2, ...):
    # t is (id issued, v = 10 i, k = i % 100, n = i), so v is unique and k = 1
    # names rows / 100; u is (id issued, w = i); s is (id issued, v = i,
    # k = i % 2, n NULL).
    c.execute("CREATE TABLE t (id int64, v int64, k int64, n int64 NULL) BTREE")
    c.execute("CREATE INDEX t_by_v ON t (v)")
    c.execute("CREATE TABLE u (id int64, w int64) BTREE")
    for a in range(0, rows, 500):
        span = range(a + 1, a + 501)
        c.execute("INSERT INTO t VALUES " + ", ".join(f"({i * 10}, {i % 100}, {i})" for i in span))
        c.execute("INSERT INTO u VALUES " + ", ".join(f"({i})" for i in span))
    c.execute("CREATE TABLE s (id int64, v int64, k int64, n int64 NULL) BTREE")
    c.execute("INSERT INTO s VALUES " + ", ".join(f"({i}, {i % 2}, NULL)" for i in range(1, 11)))


def counts(c):
    """calls, rows examined and pages by shape, summed over its bindings."""
    out = {}
    fields, rows, _, _ = c.execute(
        "SELECT fetch_id, shape_text, calls, rows_examined, pages FROM sys.statement_stats")
    for row in rows:
        fid, text, calls, examined, pages = [kwp.render_value(f, r) for f, r in zip(fields, row)]
        have = out.setdefault((fid, text), [0, 0, 0])
        for i, x in enumerate((calls, examined, pages)):
            have[i] += int(x) if x not in (None, "NULL", "") else 0
    return out


S = "SELECT id FROM t WHERE "
J = "SELECT t.id, u.w FROM t JOIN u ON t.id = u.id WHERE t.v = 5000"
TOP = "SELECT id FROM t WHERE k = 1%s ORDER BY id LIMIT 1"

# label, with C0, parameters, without C0 (None: no C0-free form reads a relation), parameters
COST = [
    ("? IS NULL AND v = ?, NULL", S + "? IS NULL AND v = ?", [NULL, I(5000)], S + "v = ?", [I(5000)]),
    ("? IS NULL AND v = ?, 7", S + "? IS NULL AND v = ?", [I(7), I(5000)], None, []),
    ("(? IS NULL OR v = ?), 5000", S + "(? IS NULL OR v = ?)", [I(5000), I(5000)], S + "v = ?", [I(5000)]),
    ("(? IS NULL OR v = ?) AND k = ?, 5000", S + "(? IS NULL OR v = ?) AND k = ?",
     [I(5000), I(5000), I(0)], S + "v = ? AND k = ?", [I(5000), I(0)]),
    ("(? IS NULL OR k = ?) AND v = ?, NULL", S + "(? IS NULL OR k = ?) AND v = ?",
     [NULL, I(1), I(5000)], S + "v = ?", [I(5000)]),
    ("7 IS NULL", S + "7 IS NULL", [], None, []),
    ("join AND NULL IS NULL", J + " AND NULL IS NULL", [], J, []),
    ("join AND 7 IS NULL", J + " AND 7 IS NULL", [], None, []),
    ("k = 1 ORDER BY id LIMIT 1 AND NULL IS NULL", TOP % " AND NULL IS NULL", [], TOP % "", []),
    ("COUNT(*) k = 1 AND NULL IS NULL", "SELECT COUNT(*) FROM t WHERE k = 1 AND NULL IS NULL", [],
     "SELECT COUNT(*) FROM t WHERE k = 1", []),
    ("UPDATE v = 5000 AND NULL IS NULL", "UPDATE t SET n = 1 WHERE v = 5000 AND NULL IS NULL", [],
     "UPDATE t SET n = 1 WHERE v = 5000", []),
    ("DELETE v = -1 AND NULL IS NULL", "DELETE FROM t WHERE v = -1 AND NULL IS NULL", [],
     "DELETE FROM t WHERE v = -1", []),
    ("FOR UPDATE v = 5000 AND NULL IS NULL", S + "v = 5000 AND NULL IS NULL FOR UPDATE", [],
     S + "v = 5000 FOR UPDATE", []),
]


def run(c, sql, params, times):
    """Times one execution into `times`; a locking read inside a transaction,
    whose BEGIN and ROLLBACK are not timed."""
    locking = sql.endswith("FOR UPDATE")
    if locking:
        c.begin()
    try:
        a = time.perf_counter()
        out = c.execute(sql, params)
        times.append((time.perf_counter() - a) * 1e3)
        return out
    finally:
        if locking:
            c.rollback()


def timed(c, sql, params, reps):
    before = counts(c)
    ms = []
    try:
        for _ in range(reps):
            _, rows, _, affected = run(c, sql, params, ms)
    except kwp.KwpError as e:
        return "refused: " + str(e)[:110]
    work = "not found"
    for key, now in counts(c).items():
        was = before.get(key, [0, 0, 0])
        if now[0] - was[0] == reps and "statement_stats" not in (key[1] or ""):
            work = f"{(now[1] - was[1]) / reps:.0f} examined, {(now[2] - was[2]) / reps:.0f} pages"
    return (f"{statistics.median(ms):.3f} ms ({min(ms):.3f} to {max(ms):.3f}), "
            f"{max(len(rows), affected)} rows, {work}")


Q = "SELECT id FROM s WHERE "
MANY = "(SELECT k FROM s)"
ANSWERS = [
    ("Q4, true leaf first", Q + f"(NULL IS NULL OR id = {MANY})"),
    ("Q4, true leaf last", Q + f"(id = {MANY} OR NULL IS NULL)"),
    ("Q4, native tree, true leaf first", Q + f"(id >= 0 OR k = {MANY.replace('k', 'v')})"),
    ("Q4, native tree, true leaf last", Q + f"(k = {MANY.replace('k', 'v')} OR id >= 0)"),
    ("Q4, FALSE AND, subquery first", Q + f"id = {MANY} AND 7 IS NULL"),
    ("Q4, FALSE AND, subquery last", Q + f"7 IS NULL AND id = {MANY}"),
    ("Q4, division in a dropped leaf", Q + "(NULL IS NULL OR 1 / v = 1)"),
    ("Q4, literal division in a dropped leaf", Q + "(NULL IS NULL OR k = 1 / 0)"),
    ("R2, unknown column dropped", Q + "(NULL IS NULL OR nosuch = 1)"),
    ("R2, mistyped literal dropped", Q + "(NULL IS NULL OR k = 'x')"),
    ("R2, unknown relation dropped", Q + "(NULL IS NULL OR EXISTS (SELECT * FROM nosuch))"),
    ("R5, FALSE under COUNT(*)", "SELECT COUNT(*) FROM s WHERE 7 IS NULL"),
    ("R5, FALSE under GROUP BY", "SELECT v, COUNT(*) FROM s WHERE 7 IS NULL GROUP BY v"),
    ("NOT of a constant", Q + "NOT (7 IS NULL)"),
    ("IS NOT NULL", Q + "7 IS NOT NULL"),
    ("string literal", Q + "'x' IS NULL"),
    ("numeric literal", Q + "1.5 IS NOT NULL AND id = 1"),
    ("TRUE as a name", Q + "TRUE IS NULL"),
    ("FALSE in a parenthesised term", Q + "(7 IS NULL AND v = 1)"),
    ("IN subquery over FALSE", Q + "id NOT IN (SELECT k FROM s WHERE 7 IS NULL)"),
    ("catalog view", "SELECT name FROM sys.tables WHERE name = 's' AND NULL IS NULL"),
    ("write, FALSE", "DELETE FROM s WHERE 7 IS NULL"),
    ("view", "CREATE VIEW sv AS SELECT id, v FROM s WHERE NULL IS NULL AND v = 1"),
    ("view read", "SELECT id FROM sv WHERE id < 4"),
    ("Cabin predicate", "CREATE CABIN ON s (v = 1 AND NULL IS NULL)"),
    ("plan", "CREATE PLAN sp FOR SELECT s.id FROM s JOIN u ON s.id = u.id WHERE NULL IS NULL "
             "VARIANT a ELSE ORDER (u, s)"),
    ("template, SELECT",
     "CREATE TEMPLATE q1 (a int64, b int64) AS SELECT id FROM s WHERE ($a IS NULL OR v = $a) AND k = $b; END"),
    ("template, its state", "SELECT name, state, plans, kept_parses FROM sys.templates"),
    ("template, call NULL", "CALL q1 (NULL, 1)"),
    ("template, call 1", "CALL q1 (1, 1)"),
    ("template, UPDATE",
     "CREATE TEMPLATE q2 (a int64) AS UPDATE s SET n = 1 WHERE ($a IS NULL OR v = $a); END"),
    ("template, one row by C0",
     "CREATE TEMPLATE q3 (a int64) AS SELECT v INTO $x FROM s WHERE ($a IS NULL OR id = $a) FOR UPDATE; "
     "UPDATE s SET n = $x WHERE id = 1; END"),
]


def answer(c, sql):
    try:
        fields, rows, tag, affected = c.execute(sql)
    except kwp.KwpError as e:
        return "refused: " + str(e)[:230]
    shown = ["(" + ", ".join(str(kwp.render_value(f, x)) for f, x in zip(fields, r)) + ")"
             for r in rows[:4]]
    return f"{len(rows)} rows {' '.join(shown)} | {tag}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--server", required=True)
    ap.add_argument("--dir", required=True)
    ap.add_argument("--port", type=int, default=15987)
    ap.add_argument("--rows", type=int, default=200000)
    ap.add_argument("--reps", type=int, default=7)
    ap.add_argument("--sort-max-rows", type=int, help="the layer's row cap; the server's default if absent")
    a = ap.parse_args()
    p, c = start(a.server, a.dir, a.port, a.sort_max_rows)
    try:
        print("loadavg", open("/proc/loadavg").read().strip())
        began = time.time()
        load(c, a.rows)
        print(f"loaded {a.rows} rows in {time.time() - began:.1f} s\n\n== cost ==")
        for label, with_c0, params, without, plain in COST:
            if without is not None:
                run(c, without, plain, [])  # warm
            print(label)
            print("   with    ", timed(c, with_c0, params, a.reps))
            if without is not None:
                print("   without ", timed(c, without, plain, a.reps))
        print("\n== answers ==")
        for label, sql in ANSWERS:
            print(f"{label}\n   {sql}\n   -> {answer(c, sql)}")
        print("\nloadavg", open("/proc/loadavg").read().strip())
        c.close()
    finally:
        p.terminate()
        p.wait(60)


if __name__ == "__main__":
    main()
