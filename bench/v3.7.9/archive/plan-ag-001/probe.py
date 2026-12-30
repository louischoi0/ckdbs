#!/usr/bin/env python3
"""PLAN-AG-001's premise probe: what an index step reads today against a
spelling the engine already serves that reads what the order's arm would read.
Read as orders of magnitude: one server, one session, no measurement lock."""
import os, random, statistics, subprocess, sys, time, json
sys.path.insert(0, sys.argv[2])
import ckdbs_cli
BIN, WORK = sys.argv[1], sys.argv[3]
N = 200_000
def q(c, s):
    r = c.send_command(s)
    if r.startswith("ERR"): raise SystemExit(f"{s[:200]}\n -> {r[:400]}")
    return r
subprocess.run(["rm", "-rf", WORK]); os.makedirs(WORK)
open(f"{WORK}/c", "w").write(f"data_file = {WORK}/k.db\ncores = 1\nport = 15999\nbuffer_pool_frames = 65536\ndurability = relaxed\n")
srv = subprocess.Popen([BIN, "--config", f"{WORK}/c"], cwd=WORK, stdout=open(f"{WORK}/err", "w"), stderr=subprocess.STDOUT)
try:
    for _ in range(100):
        try: c = ckdbs_cli.ServerConnection("127.0.0.1", 15999, timeout=120); break
        except OSError: time.sleep(0.1)
    # st: 5 values; acct: 100; grp: 2,000 (100 rows); kd: 50; ts: 1..N shuffled
    q(c, "CREATE TABLE t (id int64 PRIMARY KEY, st int64, acct int64, grp int64, kd int64, ts int64)")
    q(c, "CREATE TABLE p (id int64 PRIMARY KEY, v int64)")
    rnd = random.Random(7); ts = list(range(1, N + 1)); rnd.shuffle(ts)
    rows = [(i, rnd.randrange(5), rnd.randrange(100), rnd.randrange(1, 2001), rnd.randrange(50), ts[i - 1]) for i in range(1, N + 1)]
    for o in range(0, N, 1000):
        q(c, "INSERT INTO t VALUES " + ", ".join(str(r) for r in rows[o:o + 1000]))
    for o in range(1, 2001, 1000):
        q(c, "INSERT INTO p VALUES " + ", ".join(f"({i}, 0)" for i in range(o, o + 1000)))
    out = []
    def cell(name, sql, reps=9):
        rs = [q(c, sql) for _ in range(2)]
        t = []
        for _ in range(reps):
            a = time.perf_counter(); r = q(c, sql); t.append((time.perf_counter() - a) * 1e3)
        an = q(c, "ANALYZE " + sql)
        steps = [l for l in an.replace("\\n", "\n").split("\n") if l.startswith("step ")]
        d = dict(name=name, sql=sql, ms=round(statistics.median(t), 3), rows=r.count("\\n"), steps=steps, reply=r)
        out.append(d); print(name, d["ms"], "ms rows", d["rows"]); [print("   ", s) for s in steps]; return d
    def same(a, b): assert sorted(a["reply"].split("\\n")) == sorted(b["reply"].split("\\n")), (a["name"], b["name"])
    q(c, "CREATE INDEX t_st ON t (st)")
    a = cell("limit.today", "SELECT id, v0.ts FROM t AS v0 WHERE v0.st = 1 LIMIT 10".replace("v0.ts", "ts").replace("v0.st", "st").replace(" AS v0", ""))
    b = cell("limit.ordered", "SELECT id, ts FROM t WHERE st = 1 ORDER BY id LIMIT 10"); assert a["reply"] == b["reply"]
    # The price of stopping where nothing stops it: no row passes, so both read every entry.
    a = cell("limit.none.today", "SELECT id, ts FROM t WHERE st = 1 AND ts = 0 LIMIT 10")
    b = cell("limit.none.ordered", "SELECT id, ts FROM t WHERE st = 1 AND ts = 0 ORDER BY id LIMIT 10")
    q(c, "DROP INDEX t_st")
    q(c, "CREATE INDEX t_grp ON t (grp)")
    cell("exists.today", "SELECT p.id FROM p WHERE EXISTS (SELECT * FROM t WHERE t.grp = p.id)")
    a = cell("limit.few.today", "SELECT id, ts FROM t WHERE grp = 5 LIMIT 10", 99)
    b = cell("limit.few.ordered", "SELECT id, ts FROM t WHERE grp = 5 ORDER BY id LIMIT 10", 99); assert a["reply"] == b["reply"]
    q(c, "DROP INDEX t_grp")
    q(c, "CREATE INDEX t_acct ON t (acct)")
    cell("exists.wide", "SELECT p.id FROM p WHERE p.id <= 99 AND EXISTS (SELECT * FROM t WHERE t.acct = p.id)")
    q(c, "DROP INDEX t_acct")
    q(c, "CREATE INDEX t_gap ON t (acct, kd, grp)")
    a = cell("gap.today", "SELECT id, ts FROM t WHERE acct = 7 AND grp = 11")
    a2 = cell("gap.today10", "SELECT id, ts FROM t WHERE acct = 7 AND grp BETWEEN 1 AND 200")
    q(c, "DROP INDEX t_gap"); q(c, "CREATE INDEX t_cov ON t (acct, kd) COVERING (grp)")
    b = cell("gap.covered", "SELECT id, ts FROM t WHERE acct = 7 AND grp = 11"); same(a, b)
    b = cell("gap.covered10", "SELECT id, ts FROM t WHERE acct = 7 AND grp BETWEEN 1 AND 200"); same(a2, b)
    q(c, "DROP INDEX t_cov")
    for col, vals in (("st", 5), ("acct", 100), ("grp", 2001)):
        q(c, f"CREATE INDEX t_sk ON t ({col}, ts)")
        w = "ts BETWEEN 5000 AND 5099"
        a = cell(f"skip.{col}.today", f"SELECT id, ts FROM t WHERE {w}")
        try:
            b = cell(f"skip.{col}.list", f"SELECT id, ts FROM t WHERE {col} IN ({', '.join(map(str, range(vals)))}) AND {w}"); same(a, b)
        except SystemExit as e: print(col, str(e)[-300:])
        q(c, "DROP INDEX t_sk")
    for d in out: d.pop("reply")
    json.dump(out, open(f"{WORK}/../probe.json", "w"), indent=1)
finally:
    srv.kill()
