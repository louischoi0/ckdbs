#!/usr/bin/env python3
"""PLAN-AG-001-S2's A/B: an entry judged by its whole key, against S1's engine.

  entry_ab.py --old <kds_server> --new <kds_server> --dir <new disk directory>
              [--only TEXT] [--loads N] [--pairs N] [--block-s S]

S1's driver (`../plan-ag-001-s1/stream_ab.py`) over this stage's cells. An
"acct = 7" cell reads 1,983 entries. No timed write writes a row.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../plan-ag-001-s1"))
import stream_ab as ab  # noqa: E402

G, E = ab.G, ab.E
W = "UPDATE t SET ts = 0 WHERE "
KEY = [
    ("a conjunct drops all", G + "acct = 7 AND grp = 11"),
    ("a conjunct keeps a tenth", G + "acct = 7 AND grp BETWEEN 1 AND 200"),
    ("a conjunct keeps all", G + "acct = 7 AND grp > 0"),
    ("three conjuncts keep all", G + "acct = 7 AND grp > 0 AND grp <= 2000 AND kd != 99"),
    ("no conjunct on the key", G + "acct = 7"),
    ("no conjunct on the key, no row passes", G + "acct = 7 AND st = 9"),
]
ab.CELLS = [
    ("CREATE INDEX x ON t (acct, kd, grp)", KEY + [
        ("a union, a conjunct drops all of a branch", G + "acct = 7 AND grp = 11 OR id = 5"),
        ("ordered, a conjunct drops all", G + "acct = 7 AND grp = 0 ORDER BY kd, grp LIMIT 10"),
        ("ordered, a conjunct keeps all", G + "acct = 7 AND grp > 0 ORDER BY kd, grp LIMIT 100"),
        ("an UPDATE, a conjunct drops all", W + "acct = 7 AND grp = 0"),
        ("an UPDATE, a conjunct keeps all, no row passes", W + "acct = 7 AND grp > 0 AND st = 9"),
        ("an UPDATE, none on the key, no row passes", W + "acct = 7 AND st = 9")]),
    ("CREATE INDEX x ON t (acct, kd) COVERING (grp)", [
        ("covered: " + label, sql) for label, sql in KEY[:3] + KEY[4:5]]),
    ("CREATE INDEX x ON t (u)", [("one entry, no conjunct on the key", G + "u = 77")]),
    ("CREATE INDEX x ON t (u, st)", [("one entry, a conjunct keeps it", G + "u = 77 AND st >= 0")]),
    ("CREATE INDEX x ON t (grp, kd, st)", [
        ("EXISTS 2000 x 100, a conjunct drops all", E.format("", "t.grp = p.id AND t.st = 9")),
        ("EXISTS 2000 x 100, a conjunct keeps all", E.format("", "t.grp = p.id AND t.st >= 0"))]),
]

# A write's `ANALYZE` prints no step line: its first line stands for one.
steps = ab.probe.steps
ab.probe.steps = lambda c, sql: steps(c, sql) or ab.probe.text_of(c.execute("ANALYZE " + sql))[:1]

if __name__ == "__main__":
    ab.main()
