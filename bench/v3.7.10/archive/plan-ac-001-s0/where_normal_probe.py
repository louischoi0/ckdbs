#!/usr/bin/env python3
"""PLAN-AC-001's probe: a WHERE as a client writes it against its normalised
equal - part A (NOT pushed to the leaves), part B (an OR's common conjunct),
part C (an answer known empty).

  where_normal_probe.py --server <kds_server copy> --dir <new disk directory>
                        [--port N] [--rows 200000] [--reps 7]

Starts the server on a fresh data file under --dir, loads `t` (index on v),
`u` and the ten-row `s`, then prints:

  cost     each statement beside its hand-written equal, where it has one:
           the client's median, min and max (ms), the rows, and `ANALYZE`'s
           step lines (a SELECT's only)
  answers  what each form answers on `s` - rows, or the refusal - for the
           questions S0 asks (templates, pins, kept chains, sub-blocks, bytes)

S4 runs the same file on the closing build. Writes nothing outside --dir.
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


def start(server, directory, port):
    os.makedirs(directory)
    conf = os.path.join(directory, "kds.conf")
    with open(conf, "w") as f:
        f.write(f"port = {port}\nlisten_address = 127.0.0.1\nbuffer_pool_frames = 8192\ncores = 2\n")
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
    p.terminate()
    sys.exit("the server did not answer")


def load(c, rows):
    # Each VALUES row omits the tuple key, which the engine issues (1, 2, ...).
    # t is (id, v = i, k = i % 100, n = i or NULL each 10th); u is (id, w = i).
    c.execute("CREATE TABLE t (id int64, v int64, k int64, n int64 NULL) BTREE")
    c.execute("CREATE INDEX t_by_v ON t (v)")
    c.execute("CREATE TABLE u (id int64, w int64) BTREE")
    for a in range(0, rows, 500):
        span = range(a + 1, a + 501)
        c.execute("INSERT INTO t VALUES " +
                  ", ".join(f"({i}, {i % 100}, {'NULL' if i % 10 == 0 else i})" for i in span))
        c.execute("INSERT INTO u VALUES " + ", ".join(f"({i})" for i in span))
    # s: ids 1 to 10, v = i, k = i % 2, n = i with NULL at 9 and 10, x a text.
    c.execute("CREATE TABLE s (id int64, v int64, k int64, n int64 NULL, x varchar(16), "
              "iv interval) BTREE")
    c.execute("CREATE INDEX s_by_v ON s (v)")
    c.execute("INSERT INTO s VALUES " + ", ".join(
        f"({i}, {i % 2}, {'NULL' if i > 8 else i}, 'x{i}', '{i} days')" for i in range(1, 11)))


S = "SELECT id FROM t WHERE "
J = "SELECT t.id, u.w FROM t JOIN u ON t.v = u.id WHERE "
W = "UPDATE t SET n = 1 WHERE "

# part, statement, its hand-written equal (None: nothing to read)
COST = [
    ("A", S + "NOT (v < 5000 OR v > 5010)", S + "v >= 5000 AND v <= 5010"),
    ("A", S + "NOT (id != 5000)", S + "id = 5000"),
    ("A", S + "NOT (v NOT IN (5000, 5001))", S + "v IN (5000, 5001)"),
    ("A", W + "NOT (v != 5000)", W + "v = 5000"),
    ("A", W + "NOT (id < 5000 OR id > 5010)", W + "id >= 5000 AND id <= 5010"),
    ("B", S + "(v = 5000 AND k = 0) OR (v = 5000 AND k = 1)", S + "v = 5000 AND k IN (0, 1)"),
    ("B", J + "(t.v = 5000 AND t.k = 0) OR (t.v = 5000 AND t.k = 1)",
     J + "t.v = 5000 AND t.k IN (0, 1)"),
    ("B", W + "(v = 5000 AND k = 0) OR (v = 5000 AND k = 1)", W + "v = 5000 AND k IN (0, 1)"),
    ("C", S + "k = NULL", None),
    ("C", S + "v = NULL", None),
    ("C", S + "id IS NULL", None),
    ("C", S + "id >= 9 AND id <= 1", None),
    ("C", S + "v >= 9 AND v <= 1", None),
    ("C", S + "k = 1 AND k = 2", None),
    ("C", S + "v = 1 AND v = 2", None),
    ("C", S + "id = 1 AND id = 2", None),
    ("C", J + "t.k = 1 AND t.k = 2", None),
    ("C", W + "k = NULL", None),
    ("C", W + "k = 1 AND k = 2", None),
    ("C", W + "id >= 9 AND id <= 1", None),
]


def timed(c, sql, reps):
    ms = []
    for _ in range(reps):
        a = time.perf_counter()
        _, rows, _, affected = c.execute(sql)
        ms.append((time.perf_counter() - a) * 1e3)
    return (f"{statistics.median(ms):.3f} ms ({min(ms):.3f} to {max(ms):.3f}), "
            f"{max(len(rows), affected)} rows")


def steps(c, sql):
    """`ANALYZE`'s report of a SELECT, less the lines that hold a fingerprint."""
    if not sql.startswith("SELECT"):
        return []
    fields, rows, tag, _ = c.execute("ANALYZE " + sql)
    text = "\n".join([tag] + [str(kwp.render_value(f, x)) for r in rows for f, x in zip(fields, r)])
    return [line.strip() for line in text.replace("\\n", "\n").split("\n")
            if line.strip() and "fetch_id" not in line]


Q = "SELECT id FROM s WHERE "
TWO = "(v = {0} AND k = 0) OR (v = {1} AND k = 1)"
MANY = "(SELECT k FROM s)"
ANSWERS = [
    # --- three values and refusals part A has to keep
    ("A, NULL under NOT", Q + "NOT (n = 1)"),
    ("A, a BETWEEN with a NULL end under NOT", Q + "NOT (n BETWEEN NULL AND 5)"),
    ("A, its two comparisons", Q + "n < NULL OR n > 5"),
    ("A, LIKE under NOT", Q + "NOT (x LIKE 'x1%' OR v > 5)"),
    ("A, interval under NOT", Q + "NOT (iv != '3 days')"),
    ("A, interval's order", Q + "NOT (iv < '3 days')"),
    ("A, mistyped literal", Q + "NOT (v = 'x')"),
    ("A, two columns of two types", Q + "NOT (v = x)"),
    ("A, unknown column", Q + "NOT (v = 1 OR nosuch = 2)"),
    ("A, NOT over a catalog view", "SELECT name FROM sys.tables WHERE NOT (name != 's')"),
    ("A, OR over a catalog view", "SELECT name FROM sys.tables WHERE NOT (name = 's' AND oid = 1)"),
    ("A, a row's error first", Q + f"NOT (k = {MANY} OR id >= 0)"),
    ("A, a row's error last", Q + f"NOT (id >= 0 OR k = {MANY})"),
    ("A, Cabin predicate", "CREATE CABIN ON s (NOT (v != 1))"),
    # --- what a value may move today, and what a store then holds
    ("pin, met", Q + "id = 5 PLAN STRICT (ACCESS s TUPLE_KEY)"),
    ("pin, unmet by a value", Q + "id = -5 PLAN STRICT (ACCESS s TUPLE_KEY)"),
    ("pin, index over part B", Q + TWO.format(5, 5) + " PLAN STRICT (ACCESS s INDEX s_by_v)"),
    ("pin, scan over part B", Q + TWO.format(5, 5) + " PLAN STRICT (ACCESS s SCAN)"),
    ("pin, contradiction", Q + "id = 1 AND id = 2 PLAN STRICT (ACCESS s TUPLE_KEY)"),
    ("CREATE PLAN, contradiction",
     "CREATE PLAN pc FOR SELECT id FROM s WHERE v = 1 AND v = 2 VARIANT a ELSE ORDER (s) "
     "ACCESS s INDEX s_by_v"),
    ("ADVISE PLAN, contradiction", "ADVISE PLAN FOR SELECT id FROM s WHERE v = 1 AND v = 2"),
    ("WAYSTONE ON, contradiction", "WAYSTONE ON SELECT id FROM s WHERE id = 1 AND id = 2"),
    # --- templates: every integer parameter's placeholder is 1
    ("template, part B, two names",
     "CREATE TEMPLATE b2 (a int64, b int64) AS SELECT id FROM s WHERE " + TWO.format("$a", "$b") +
     "; END"),
    ("template, part B, one name",
     "CREATE TEMPLATE b1 (a int64) AS SELECT id FROM s WHERE " + TWO.format("$a", "$a") + "; END"),
    ("template, part A",
     "CREATE TEMPLATE a1 (a int64) AS SELECT id FROM s WHERE NOT (v != $a); END"),
    ("template, part C, two names",
     "CREATE TEMPLATE c2 (a int64, b int64) AS SELECT id FROM s WHERE v = $a AND v = $b; END"),
    ("template, part C, a name and a literal",
     "CREATE TEMPLATE c1 (a int64) AS SELECT id FROM s WHERE v = $a AND v = 2; END"),
    ("template, their plans", "SELECT name, plans FROM sys.templates"),
    ("template, call c1 (2)", "CALL c1 (2)"),
    ("template, call c1 (1)", "CALL c1 (1)"),
    ("template, one row by part B, two names",
     "CREATE TEMPLATE p2 (a int64, b int64) AS SELECT v INTO $x FROM s WHERE "
     "(id = $a AND k = 0) OR (id = $b AND k = 1) FOR UPDATE; "
     "UPDATE s SET n = $x WHERE id = 1; END"),
    ("template, one row by part A",
     "CREATE TEMPLATE p1 (a int64) AS SELECT v INTO $x FROM s WHERE NOT (id != $a) FOR UPDATE; "
     "UPDATE s SET n = $x WHERE id = 1; END"),
    # --- a write of the tuple key names one row
    ("key UPDATE by part A", "UPDATE s SET id = 50 WHERE NOT (id != 3)"),
    ("key UPDATE by part B", "UPDATE s SET id = 50 WHERE (id = 3 AND k = 0) OR (id = 3 AND k = 1)"),
    ("key UPDATE of none", "UPDATE s SET id = 50 WHERE id = 1 AND id = 2"),
    ("key UPDATE by NULL", "UPDATE s SET id = 50 WHERE id = NULL"),
    # --- empty blocks (R7)
    ("empty, COUNT(*)", "SELECT COUNT(*), SUM(v) FROM s WHERE k = 1 AND k = 2"),
    ("empty, EXISTS", Q + "EXISTS (SELECT * FROM s WHERE k = NULL)"),
    ("empty, NOT EXISTS", Q + "NOT EXISTS (SELECT * FROM s WHERE k = NULL)"),
    ("empty, NOT IN", Q + "id NOT IN (SELECT v FROM s WHERE k = 1 AND k = 2)"),
    ("empty, scalar", Q + "id = (SELECT v FROM s WHERE id IS NULL)"),
    ("empty, IS NULL on the padded side",
     "SELECT s.id FROM s LEFT JOIN u ON u.id = s.v + 1000000 WHERE u.id IS NULL"),
]


def answer(c, sql):
    try:
        fields, rows, tag, _ = c.execute(sql)
    except kwp.KwpError as e:
        return "refused: " + str(e)[:260]
    shown = ["(" + ", ".join(str(kwp.render_value(f, x)) for f, x in zip(fields, r)) + ")"
             for r in rows[:8]]
    return f"{len(rows)} rows {' '.join(shown)} | {tag}"


def kept(c):
    """One named statement over binds that agree and disagree: a store that kept
    an emptiness would answer the last bind with the one before it."""
    for text, binds in [("id = ? AND id = ?", [(1, 1), (1, 1), (1, 2), (1, 1)]),
                        ("id = ? AND v = ? AND v = ?", [(1, 1, 1), (1, 1, 1), (1, 1, 2), (1, 1, 1)]),
                        ("(v = ? AND k = 0) OR (v = ? AND k = 1)", [(1, 1), (1, 2), (3, 3)])]:
        name = "q%d" % abs(hash(text))
        c.prepare(name, Q + text)
        got = [len(c.execute_prepared(name, [I(v) for v in b])[1]) for b in binds]
        print(f"{Q + text}\n   binds {binds}\n   -> rows {got}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--server", required=True)
    ap.add_argument("--dir", required=True)
    ap.add_argument("--port", type=int, default=15988)
    ap.add_argument("--rows", type=int, default=200000)
    ap.add_argument("--reps", type=int, default=7)
    a = ap.parse_args()
    p, c = start(a.server, a.dir, a.port)
    try:
        print("loadavg", open("/proc/loadavg").read().strip())
        began = time.time()
        load(c, a.rows)
        print(f"loaded {a.rows} rows in {time.time() - began:.1f} s\n\n== cost ==")
        for part, sql, equal in COST:
            print(f"{part}  {sql}")
            for label, text in (("as written", sql), ("its equal", equal)):
                if text is None:
                    print("   its equal   nothing to read")
                    continue
                timed(c, text, 1)  # warm
                print(f"   {label:<11}", timed(c, text, a.reps))
                for line in steps(c, text):
                    print("              ", line)
        print("\n== kept ==")
        kept(c)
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
