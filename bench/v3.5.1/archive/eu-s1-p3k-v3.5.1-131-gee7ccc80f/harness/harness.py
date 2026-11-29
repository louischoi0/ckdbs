#!/usr/bin/env python3
"""EU-S1 equality harness for P3-K (EU-R1): every prepared statement's
answer - rows or refusal - against the same statement run as text on the
unnamed statement (no kept parse, so a fresh compile), under random values
and interleaved DDL from a second session. Usage: harness.py <port> <seed> <iters>"""
import random
import struct
import sys

sys.path.insert(0, sys.argv[4] if len(sys.argv) > 4 else ".")
import kwp  # noqa: E402

port, seed, iters = int(sys.argv[1]), int(sys.argv[2]), int(sys.argv[3])
DUMP = len(sys.argv) > 5 and sys.argv[5] == "dump"
rnd = random.Random(seed)
A = kwp.Connection("127.0.0.1", port)
B = kwp.Connection("127.0.0.1", port)


def run(conn, sql, params=None, statement=None):
    try:
        fields, rows, tag, n = conn.execute(sql, params, statement=statement)
        return ("ok", [f["name"] for f in fields], rows, tag, n)
    except kwp.KwpError as e:
        return ("err", e.code, e.message, e.position)


def ddl(sql):
    r = run(B, sql)
    return r


def i64(v):
    return (kwp.T_INT64, 0, struct.pack("<q", v))


def txt(s):
    b = s.encode()
    return (kwp.T_VARCHAR, 0, b)


SCHEMA = [
    "CREATE NAMESPACE ns2",
    "CREATE TABLE t1 (id int64, a int64, c int32, s varchar(16)) SPARE 4",
    "CREATE TABLE t2 (id int64, t1_id int64, x int64) SPARE 2",
    "CREATE TABLE ns2.t1 (id int64, a int64, c int32, s varchar(16))",
    "CREATE TABLE hk (k int32 PRIMARY KEY, v int64)",
    "CREATE TABLE h (v int64, w int64) HEAP",
]
for q in SCHEMA:
    r = ddl(q)
    assert r[0] == "ok", (q, r)
for i in range(1, 41):
    ddl(f"INSERT INTO t1 VALUES ({i}, {i % 7}, {i % 5}, 's{i}')")
    ddl(f"INSERT INTO ns2.t1 VALUES ({i}, {100 + i}, {i % 3}, 'n{i}')")
    ddl(f"INSERT INTO t2 VALUES ({i}, {(i * 3) % 45}, {i * 10})")
    ddl(f"INSERT INTO hk VALUES ({i}, {i * 2})")
    ddl(f"INSERT INTO h VALUES ({i}, {i % 4})")

STMTS = [
    ("SELECT * FROM t1 WHERE id = ?", 1),
    ("SELECT a, s FROM t1 WHERE id = ? AND a = ?", 2),
    ("SELECT t1.a, t2.x FROM t2 JOIN t1 ON t2.t1_id = t1.id WHERE t2.id = ?", 1),
    ("SELECT t2.x FROM t1 JOIN t2 ON t2.id = t1.id WHERE t1.id = ? AND t2.x = ?", 2),
    ("SELECT * FROM t1 WHERE id = ? AND c = ?", 2),
    ("SELECT * FROM t1 WHERE a = ?", 1),
    ("SELECT * FROM t1 WHERE id = ? OR id = ?", 2),
    ("SELECT * FROM t1 WHERE id IN (?, ?)", 2),
    ("SELECT * FROM t1 WHERE id = ? ORDER BY id LIMIT 1", 1),
    ("SELECT COUNT(*) FROM t1 WHERE id = ?", 1),
    ("SELECT * FROM t1 WHERE id >= ? AND id <= ?", 2),
    ("SELECT * FROM hk WHERE k = ?", 1),
    ("SELECT * FROM h WHERE keyidentity = ?", 1),
    ("SELECT id FROM t1 WHERE id = ? AND a = 3", 1),
    ("SELECT * FROM t1 WHERE id = ? AND id = ?", 2),
    ("SELECT * FROM t1 WHERE ? = id", 1),
]
for k, (sql, _) in enumerate(STMTS):
    A.prepare(f"s{k}", sql)

EDGE = [-1, 0, 1, 2, 40, 41, 1000, (1 << 48) - 1, 1 << 48, -(1 << 62), (1 << 63) - 1]


def value():
    p = rnd.random()
    if p < 0.7:
        return i64(rnd.randint(-2, 45))
    if p < 0.95:
        return i64(rnd.choice(EDGE))
    return txt(rnd.choice(["5", "x", "7"]))


def literal(p):
    t, _, raw = p
    if t == kwp.T_INT64:
        return str(struct.unpack("<q", raw)[0])
    return "'" + raw.decode() + "'"


def as_text(sql, params):
    out, it = [], iter(params)
    for ch in sql:
        out.append(literal(next(it)) if ch == "?" else ch)
    return "".join(out)


DDLS = [
    "ALTER TABLE t1 ADD COLUMN z int64 NULL",
    "CREATE INDEX t1_a ON t1 (a)",
    "DROP INDEX t1_a",
    "ALTER TABLE t1 DROP COLUMN z",
    "USE ns2",
    "USE public",
    "SET JOIN_ORDER planned",
    "SET JOIN_ORDER fixed",
    "DROP TABLE t2",
    "CREATE TABLE t2 (x int64, id int64, t1_id int64)",
    "INSERT INTO t2 VALUES (100, 1, 2)",
    "UPDATE t1 SET a = a + 1 WHERE id = 3",
    "DELETE FROM t1 WHERE id = 40",
    "INSERT INTO t1 VALUES (40, 9, 1, 'back')",
]
mismatches, compared = 0, 0
for it in range(iters):
    if it % 25 == 0:
        q = rnd.choice(DDLS)
        if q.startswith("USE"):
            # USE moves the namespace of the session that runs the statements.
            run(A, q)
        else:
            ddl(q)
    k = rnd.randrange(len(STMTS))
    sql, n = STMTS[k]
    params = [value() for _ in range(n)]
    got = run(A, None, params, statement=f"s{k}")
    if DUMP:
        print(it, k, repr(got))
        continue
    want = run(A, as_text(sql, params))
    compared += 1
    # A prepared refusal names its `?` byte, the text's its literal's (EA-R3):
    # refusals compare by code here; the dump mode compares them whole.
    g = got if got[0] == "ok" else got[:2]
    w = want if want[0] == "ok" else want[:2]
    if g != w:
        mismatches += 1
        if mismatches <= 20:
            print("MISMATCH", k, sql, [literal(p) for p in params], "\n  prepared:", got,
                  "\n  text:    ", want)
print(f"compared={compared} mismatches={mismatches}")
sys.exit(1 if mismatches else 0)
