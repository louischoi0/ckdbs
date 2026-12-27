#!/usr/bin/env python3
"""TYPE-AA-001-S0's probe for R5 and Q12: what a build that predates a type
does with a volume holding one.

  unknown_type_probe.py --server <kds_server> --older <stand-in> --dir <new disk directory>

The stand-in is this tree with `kTypeValDate` renumbered from 11 to 99 and
nothing else changed, so a `date` column written by --server is of a type
value --older has never heard of. The volume is killed, not closed, so
--older also recovers it; then --server mounts it again and reads what
--older left. The control is --older naming the same binary as --server.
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
                print("  THE SERVER DID NOT OPEN THE VOLUME, exit", p.returncode)
                return p, None
            time.sleep(0.1)
    sys.exit("no answer")


def ask(c, sql):
    try:
        fields, rows, tag, _ = c.execute(sql)
        shown = "; ".join(", ".join(kwp.render_value(f, r) or "NULL" for f, r in zip(fields, row))
                          for row in rows[:4])
        said = f"{tag} [{shown}]" if fields else tag
    except kwp.KwpError as e:
        said = "REFUSED " + str(e)
    except (ConnectionError, OSError) as e:
        said = "CONNECTION LOST " + str(e)
    print(f"  {sql[:70]:70s} -> {said[:230]}")


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--server", required=True)
    a.add_argument("--older", required=True)
    a.add_argument("--dir", required=True)
    a.add_argument("--port", type=int, default=25472)
    a = a.parse_args()
    os.makedirs(a.dir)
    print(time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime()))

    print("\n== this build writes ==")
    p, c = start(a.server, a.dir, a.port)
    long = "y" * 3000
    for sql in ("CREATE TABLE plain (id int64, n int64) BTREE",
                "CREATE TABLE bt (id int64, d date, v varchar, g int64) BTREE",
                "CREATE TABLE hp (id int64, d date, v varchar, g int64) HEAP",
                "CREATE TABLE dr (id int64, d date, v varchar) BTREE",
                "CREATE TABLE asr (id int64, d date, n int64) BTREE",
                "CREATE INDEX bt_d ON bt (d)",
                "CREATE ASSERTION two_a_day ON asr GROUP BY (d) CHECK COUNT(*) <= 2",
                "INSERT INTO asr VALUES ('2026-01-01', 1), ('2026-01-01', 2)",
                f"INSERT INTO dr VALUES ('2026-01-01', '{long}')",
                "INSERT INTO plain VALUES (1), (2)",
                f"INSERT INTO bt VALUES ('2026-01-01', '{long}', 1), ('2026-01-02', 'b', 2)",
                f"INSERT INTO hp VALUES (1, '2026-01-01', '{long}', 1), (2, '2026-01-02', 'b', 2)",
                "DELETE FROM bt WHERE id = 2"):
        ask(c, sql)
    # An open transaction's writes, for the older build's recovery to undo.
    loser = kwp.Connection("127.0.0.1", a.port, timeout=60)
    ask(loser, "BEGIN")
    ask(loser, f"INSERT INTO bt VALUES ('2026-01-03', '{long}', 3)")
    ask(loser, "UPDATE bt SET g = 77 WHERE id = 1")
    ask(c, "INSERT INTO plain VALUES (3)")
    p.kill()
    p.wait()

    print("\n== the older build mounts the killed volume ==")
    p, c = start(a.older, a.dir, a.port)
    if c is not None:
        for sql in ("SELECT * FROM plain",
                    "SELECT * FROM bt", "SELECT id FROM bt", "SELECT COUNT(*) FROM bt",
                    "SELECT id FROM hp WHERE g = 1",
                    "INSERT INTO bt VALUES (5, 'c', 5)", "UPDATE bt SET g = 9 WHERE id = 1",
                    "DELETE FROM bt WHERE id = 1", "DELETE FROM hp WHERE id = 1",
                    "INSERT INTO hp VALUES (5, '2026-01-05', 'c', 5)", "UPDATE hp SET g = 9 WHERE id = 1",
                    "CREATE INDEX hp_g ON hp (g)", "CREATE INDEX bt_g ON bt (g)",
                    "INSERT INTO asr VALUES ('2026-01-01', 3)", "DROP TABLE dr",
                    "DESCRIBE bt",
                    "INSERT INTO plain VALUES (4)"):
            ask(c, sql)
        time.sleep(3)  # core 0's ticks: the retire, the slot release
        p.terminate()
        p.wait(timeout=60)

    print("\n== this build mounts it again ==")
    p, c = start(a.server, a.dir, a.port)
    if c is not None:
        for sql in ("SELECT * FROM plain", "SELECT id, d, g, LENGTH(v) FROM bt",
                    "SELECT id FROM bt WHERE d = '2026-01-01'", "SELECT id, d, g FROM hp",
                    f"SELECT id FROM bt WHERE v = '{long}'", f"SELECT id FROM hp WHERE v = '{long}'",
                    "SELECT id, d, n FROM asr", "INSERT INTO asr VALUES ('2026-01-01', 3)",
                    "INSERT INTO asr VALUES ('2026-01-02', 3)", "SELECT * FROM dr",
                    "DROP ASSERTION two_a_day",
                    "CREATE ASSERTION two_a_day ON asr GROUP BY (d) CHECK COUNT(*) <= 2",
                    "INSERT INTO asr VALUES ('2026-01-01', 4)", "INSERT INTO asr VALUES ('2026-01-03', 4)"):
            ask(c, sql)
        p.terminate()
        p.wait(timeout=60)


if __name__ == "__main__":
    main()
