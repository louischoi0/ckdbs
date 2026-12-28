#!/usr/bin/env python3
"""TYPE-AB-001-S0's probe for H1 and for the order's section 1.3.

  precision_probe.py --server <kds_server> --dir <new disk directory>

H1: two relations hold the same decimals, `narrow.a` declared decimal(10,2)
and `raised.a` decimal(18,2) - what C0 would make of it - and each statement
is put to both. `b` stays decimal(10,2) in both; `d` is (10,6) and (18,6), `w`
the wide type at (19,2) and (38,2). A pair of answers that differ is a
statement a raised precision changes.

Section 1.3: the four statements an operator writes today to change a
column's type, and what a positional INSERT means before and after them.
Reads and writes no repository file.
"""
import argparse
import os
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
import kwp  # noqa: E402


def start(server, directory, port):
    conf = os.path.join(directory, "kds.conf")
    with open(conf, "w") as f:
        f.write(f"port = {port}\nlisten_address = 127.0.0.1\nbuffer_pool_frames = 8192\ncores = 2\n")
    out = open(os.path.join(directory, "server.out"), "a")
    p = subprocess.Popen([server, os.path.join(directory, "p.db"), "--config", conf,
                          "--log-dir", directory], stdout=out, stderr=out)
    for _ in range(200):
        try:
            return p, kwp.Connection("127.0.0.1", port, timeout=60)
        except OSError:
            if p.poll() is not None:
                sys.exit(f"the server exited {p.returncode}")
            time.sleep(0.1)
    sys.exit("no answer")


def ask(c, sql):
    try:
        fields, rows, tag, _ = c.execute(sql)
        shown = "; ".join(", ".join(kwp.render_value(f, r) or "NULL" for f, r in zip(fields, row))
                          for row in rows[:4])
        return f"[{shown}]" if fields else str(tag)
    except kwp.KwpError as e:
        return "REFUSED " + str(e)


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--server", required=True)
    a.add_argument("--dir", required=True)
    a.add_argument("--port", type=int, default=25473)
    a = a.parse_args()
    os.makedirs(a.dir)
    print(time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime()))
    p, c = start(a.server, a.dir, a.port)

    for t, pr, wide in (("narrow", 10, 19), ("raised", 18, 38)):
        for sql in (f"CREATE TABLE {t} (id int64, a decimal({pr},2), b decimal(10,2), "
                    f"d decimal({pr},6), w decimal({wide},2)) BTREE",
                    f"INSERT INTO {t} VALUES ('2.00', '3.00', '3.000000', '2.00'), "
                    "('5.00', '5.00', '7.000000', '5.00')"):
            said = ask(c, sql)
            if said.startswith("REFUSED"):
                sys.exit(sql + " -> " + said)

    print("\n== H1: one statement over the narrower and over the raised precision ==")
    for sql in ("SELECT id FROM {t} WHERE a = '5.00'",
                "SELECT x.id FROM {t} x JOIN {t} y ON x.a = y.b",
                "SELECT id FROM {t} WHERE a = b",
                "SELECT id FROM {t} WHERE a IN (SELECT b FROM {t})",
                "SELECT SUM(a) FROM {t}",
                "SELECT AVG(a) FROM {t}",
                "SELECT id + 0 FROM {t} WHERE a = b",
                "SELECT a + b FROM {t}",
                "SELECT COALESCE(a, b) FROM {t}",
                "SELECT a FROM {t} UNION SELECT b FROM {t}",
                "SELECT a / 3 FROM {t}",
                "SELECT 1 / d FROM {t}",
                "SELECT w / 3 FROM {t}",
                "SELECT a * a FROM {t}",
                "UPDATE {t} SET b = a WHERE id = 1",
                "UPDATE {t} SET a = a + b WHERE id = 1",
                "UPDATE {t} SET a = a * 99999999 WHERE id = 2"):
        narrow, raised = (ask(c, sql.format(t=t)) for t in ("narrow", "raised"))
        verdict = "same   " if narrow.replace("narrow", "raised") == raised else "DIFFERS"
        print(f"{verdict} {sql.format(t='t')}")
        if verdict == "DIFFERS":
            print(f"          before: {narrow[:200]}\n          raised: {raised[:200]}")

    print("\n== section 1.3: the four statements today, and a positional INSERT ==")
    for sql in ("CREATE TABLE m (id int64, x int32, y int64) BTREE SPARE 1",
                "INSERT INTO m VALUES (NULL, 1, 100)",
                "ALTER TABLE m ALTER COLUMN x TYPE int64",
                "ALTER TABLE m ADD x2 int64 NOT NULL",
                "ALTER TABLE m ADD x2 int64 NULL",
                "UPDATE m SET x2 = CAST(x AS int64)",
                "ALTER TABLE m DROP x",
                "ALTER TABLE m RENAME COLUMN x2 TO x",
                "INSERT INTO m VALUES (NULL, 1, 100)",
                "SELECT x, y FROM m",
                "CREATE INDEX m_x ON m (x)"):
        print(f"  {sql:48s} -> {ask(c, sql)[:230]}")
    p.terminate()
    p.wait(timeout=60)


if __name__ == "__main__":
    main()
