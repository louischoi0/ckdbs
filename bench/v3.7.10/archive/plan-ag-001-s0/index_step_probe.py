#!/usr/bin/env python3
"""PLAN-AG-001's probe: an index step beside a spelling the engine already
serves that reads what the order's arm would read (the order's section 1.2),
and what the engine answers today to the questions S0 asks.

  index_step_probe.py --server <kds_server copy> --dir <new disk directory>
                      [--port N] [--rows 200000] [--cell-s 0.4]

Starts the server under --dir on CPU 2, the client on CPU 4, then prints:

  cost     each statement: p0, p50, p99 of the client's time, the rows, and
           `ANALYZE`'s step lines. The statements of one group are run in
           alternating blocks. Replies said to be equal are compared.
  answers  what each form answers on the ten-row btree `s` and heap `h` -
           rows, a plan, or the refusal; the last block under `indexes = off`

S5 runs the same file on the closing build. Writes nothing outside --dir.
"""
import argparse
import os
import random
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
import kwp  # noqa: E402


def start(server, directory, port, extra=""):
    os.makedirs(directory)
    conf = os.path.join(directory, "kds.conf")
    with open(conf, "w") as f:
        f.write(f"port = {port}\nlisten_address = 127.0.0.1\nbuffer_pool_frames = 65536\n"
                f"cores = 1\ndurability = relaxed\n{extra}")
    out = open(os.path.join(directory, "server.out"), "w")
    p = subprocess.Popen(["taskset", "-c", "2", server, os.path.join(directory, "p.db"),
                          "--config", conf, "--log-dir", directory], stdout=out, stderr=out)
    for _ in range(200):
        try:
            return p, kwp.Connection("127.0.0.1", port, timeout=300)
        except OSError:
            if p.poll() is not None:
                sys.exit("the server stopped; see " + out.name)
            time.sleep(0.1)
    p.terminate()
    sys.exit("the server did not answer")


def device_reads(p):
    with open(f"/proc/{p.pid}/io") as f:
        return dict(line.split(": ") for line in f.read().splitlines())["read_bytes"]


def text_of(reply):
    fields, rows, tag, _ = reply
    return [str([kwp.render_value(f, x) for f, x in zip(fields, r)]) for r in rows] + [str(tag)]


def steps(c, sql):
    out = "\n".join(text_of(c.execute("ANALYZE " + sql))).replace("\\n", "\n").replace("']", "")
    return [line.strip() for line in out.split("\n") if "opens=" in line]


def answer(c, sql):
    try:
        out = "\n".join(text_of(c.execute(sql))).replace("\\n", "\n")
        return "\n      ".join(x for x in out.split("\n") if x.strip() and "fetch_id" not in x)
    except Exception as e:  # the refusal is the answer
        return f"refused: {e}"


def load(c, n):
    # st: 5 values; acct: 100; grp: 2,000; kd: 50; ts: 1..n shuffled; u = i.
    c.execute("CREATE TABLE t (id int64 PRIMARY KEY, st int64, acct int64, grp int64, kd int64, "
              "ts int64, u int64)")
    c.execute("CREATE TABLE p (id int64 PRIMARY KEY, v int64)")
    # l: value k of w is held by k rows, scattered over the relation.
    c.execute("CREATE TABLE l (id int64 PRIMARY KEY, w int64, v int64)")
    rnd = random.Random(7)
    ts = list(range(1, n + 1))
    rnd.shuffle(ts)
    rows = [(i, rnd.randrange(5), rnd.randrange(100), rnd.randrange(1, 2001), rnd.randrange(50),
             ts[i - 1], i) for i in range(1, n + 1)]
    runs = [k for k in (1, 4, 10, 30, 100, 300, 1000, 10000) for _ in range(k)]
    runs += [0] * (n // 2 - len(runs))
    rnd.shuffle(runs)
    for name, data in (("t", rows), ("l", [(i + 1, w, i) for i, w in enumerate(runs)]),
                       ("p", [(i, 0) for i in range(1, 2001)])):
        for o in range(0, len(data), 1000):
            c.execute(f"INSERT INTO {name} VALUES " + ", ".join(map(str, data[o:o + 1000])))


# (index DDL for the group, [(label, statement)...], replies equal?)
G = "SELECT id, ts FROM t WHERE "
E = "SELECT p.id FROM p WHERE {}EXISTS (SELECT * FROM t WHERE {})"
L = "SELECT id, v FROM l WHERE w = {} {}LIMIT {}"
O = "ORDER BY id "
GAP = "SELECT id, ts FROM t WHERE acct = 7 AND grp "


def groups():
    st, wd = "CREATE INDEX x ON t (st)", "CREATE INDEX x ON l (w)"
    yield st, [("A limit today", G + "st = 1 LIMIT 10"),
               ("A limit ordered", G + "st = 1 ORDER BY id LIMIT 10"),
               ("A limit walk", G + "st = 1 LIMIT 10 PLAN STRICT (ACCESS t SCAN)")], True
    yield st, [("A none today", G + "st = 1 AND ts = 0 LIMIT 10"),
               ("A none ordered", G + "st = 1 AND ts = 0 ORDER BY id LIMIT 10")], True
    for k in (1, 4, 10, 30, 100, 300, 1000, 10000):
        yield wd, [(f"A leaf {k} today", L.format(k, "", 1)),
                   (f"A leaf {k} ordered", L.format(k, O, 1))], True
    yield "CREATE INDEX x ON t (u)", [("A exists 2000 x 1", E.format("", "t.u = p.id"))], False
    yield "CREATE INDEX x ON t (grp)", [("A exists 2000 x 100", E.format("", "t.grp = p.id")),
                                        ("A not exists", E.format("NOT ", "t.grp = p.id"))], False
    yield "CREATE INDEX x ON t (acct)", [
        ("A exists 99 x 2000", E.format("p.id <= 99 AND ", "t.acct = p.id"))], False
    for ddl, kind in (("CREATE INDEX x ON t (acct, kd, grp)", "today"),
                      ("CREATE INDEX x ON t (acct, kd) COVERING (grp)", "covered")):
        yield ddl, [(f"B none kept, {kind}", GAP + "= 11"),
                    (f"B a tenth kept, {kind}", GAP + "BETWEEN 1 AND 200"),
                    (f"B none kept, a write, {kind}",
                     "UPDATE t SET v0 = 1 WHERE acct = 7 AND grp = 11".replace("v0", "kd"))], False
    for col, n in (("st", 5), ("acct", 100), ("grp", 2001)):
        w = "ts BETWEEN 5000 AND 5099"
        inside = ", ".join(map(str, range(n)))
        yield f"CREATE INDEX x ON t ({col}, ts)", [
            (f"D {n} today", G + w), (f"D {n} list", G + f"{col} IN ({inside}) AND {w}")], True


def cost(c, p, cell_s):
    for ddl, cells, same in groups():
        c.execute(ddl)
        times = {label: [] for label, _ in cells}
        replies = {}
        for _, sql in cells:
            c.execute(sql)
        before = device_reads(p)
        for _ in range(5):  # five alternating blocks
            for label, sql in cells:
                end = time.perf_counter() + cell_s / 5
                while time.perf_counter() < end:
                    a = time.perf_counter()
                    r = c.execute(sql)
                    times[label].append((time.perf_counter() - a) * 1e6)
                replies[label] = r
        print(f"\n{ddl}   [device bytes read: {int(device_reads(p)) - int(before)}]")
        for label, sql in cells:
            us = sorted(times[label])
            print(f"  {label:<28} p0 {us[0]:.1f}  p50 {us[len(us) // 2]:.1f}  "
                  f"p99 {us[int(len(us) * 0.99)]:.1f} us  n={len(us)}  "
                  f"rows={len(replies[label][1])}\n      {sql[:150]}")
            for line in steps(c, sql) if sql.startswith("SELECT") else []:
                print("        ", line)
        if same:
            body = [sorted(text_of(r)[:-1]) for r in replies.values()]
            print("  replies equal:", all(b == body[0] for b in body))
        c.execute("DROP INDEX x")


def answers(t):
    q = f"SELECT id FROM {t} WHERE w = 1"
    pin = " PLAN STRICT (ACCESS " + t + " {})"
    yield from [
        ("the rows", f"SELECT id, v, w FROM {t}"),
        ("key 1 deleted", f"DELETE FROM {t} WHERE id = 1"),
        ("key 1 again", f"INSERT INTO {t} (id, v, w) VALUES (1, 10, 1)"),
        ("the walk's order", f"SELECT id FROM {t}"),
        ("LIMIT, no plan", q + " LIMIT 2"),
        ("LIMIT, its report", "ANALYZE " + q + " LIMIT 2"),
        ("LIMIT, by the index", q + " LIMIT 2" + pin.format(f"INDEX {t}_by_w")),
        ("LIMIT, by the walk", q + " LIMIT 2" + pin.format("SCAN")),
        ("LIMIT, PROBE", q + " LIMIT 2" + pin.format(f"INDEX {t}_by_w (PROBE)")),
        ("LIMIT, ORDERED", q + " LIMIT 2" + pin.format(f"INDEX {t}_by_w (ORDERED)")),
        ("LIMIT, a range", f"SELECT id FROM {t} WHERE v BETWEEN 10 AND 100 LIMIT 2"),
        ("ordered, no plan", q + " ORDER BY id LIMIT 2"),
        ("ordered, its report", "ANALYZE " + q + " ORDER BY id LIMIT 2"),
        ("ordered, PROBE", q + " ORDER BY id LIMIT 2" + pin.format(f"INDEX {t}_by_w (PROBE)")),
        ("CAP after a name", q + pin.format(f"INDEX {t}_by_w CAP 5")),
        ("CAP after INDEX", q + pin.format("INDEX CAP 5")),
        ("an index named cap", q + pin.format("INDEX cap")),
        ("SKIP", q + pin.format(f"INDEX {t}_by_w (SKIP)")),
        ("a template", f"CREATE TEMPLATE l_{t} (a int64) AS SELECT id FROM {t} WHERE w = $a "
                       "LIMIT 2; END"),
        ("its stored plan", f"SELECT name, plans FROM sys.templates WHERE name = 'l_{t}'"),
        ("its call", f"CALL l_{t} (1)"),
        ("a plan with a form", f"CREATE PLAN f_{t} FOR SELECT id FROM {t} WHERE w = 1 LIMIT 2 "
                               f"VARIANT a ELSE ORDER ({t}) ACCESS {t} INDEX {t}_by_w (PROBE)"),
        ("the statement under it", "ANALYZE " + q + " LIMIT 2"),
        ("EXISTS", f"ANALYZE SELECT id FROM p WHERE EXISTS (SELECT * FROM {t} WHERE {t}.w = p.id)"),
        ("IN", f"ANALYZE SELECT id FROM p WHERE id IN (SELECT id FROM {t} WHERE {t}.w = p.id)"),
        ("UPDATE FROM, one row each", f"UPDATE p SET v = 5 FROM {t} WHERE {t}.v = p.id"),
        ("UPDATE FROM, two rows", f"UPDATE p SET v = 5 FROM {t} WHERE {t}.w = p.id"),
    ]


def small(c):
    for name, form in (("s", "BTREE"), ("h", "HEAP")):
        c.execute(f"CREATE TABLE {name} (id int64 PRIMARY KEY, v int64, w int64) {form}")
        c.execute(f"CREATE INDEX {name}_by_v ON {name} (v)")
        c.execute(f"CREATE INDEX {name}_by_w ON {name} (w)")
        c.execute(f"INSERT INTO {name} (id, v, w) VALUES " + ", ".join(
            f"({i}, {i * 10}, {i % 3})" for i in range(1, 11)))
    c.execute("CREATE TABLE k (a varchar(16) PRIMARY KEY, v int64) BTREE")
    c.execute("INSERT INTO k (a, v) VALUES ('x', 1), ('y', 2)")


def ask(c, title, pairs):
    print(f"\n== answers, {title} ==")
    for label, sql in pairs:
        print(f"{label}\n   {sql}\n   -> {answer(c, sql)}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--server", required=True)
    ap.add_argument("--dir", required=True)
    ap.add_argument("--port", type=int, default=15987)
    ap.add_argument("--rows", type=int, default=200000)
    ap.add_argument("--cell-s", type=float, default=0.4)
    a = ap.parse_args()
    os.sched_setaffinity(0, {4})
    os.makedirs(a.dir)
    print("loadavg", open("/proc/loadavg").read().strip())
    p, c = start(a.server, os.path.join(a.dir, "on"), a.port)
    try:
        began = time.time()
        load(c, a.rows)
        print(f"loaded in {time.time() - began:.1f} s\n\n== cost ==")
        cost(c, p, a.cell_s)
        small(c)
        ask(c, "btree", answers("s"))
        ask(c, "heap", answers("h"))
        ask(c, "a hashed key", [
            ("its plan", "ANALYZE SELECT v FROM k WHERE a = 'x' LIMIT 1")])
        c.close()
    finally:
        p.terminate()
        p.wait(60)
    p, c = start(a.server, os.path.join(a.dir, "off"), a.port, "indexes = off\n")
    try:
        small(c)
        for t in ("s", "h"):
            ask(c, f"indexes = off, {t}", list(answers(t))[1:8] + list(answers(t))[11:13])
        c.close()
    finally:
        p.terminate()
        p.wait(60)
    print("\nloadavg", open("/proc/loadavg").read().strip())


if __name__ == "__main__":
    main()
