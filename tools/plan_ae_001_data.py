#!/usr/bin/env python3
"""PLAN-AE-001: the relation every stage reads, its columns' distributions exact.

`instructions/v3.7.0/workorder-plan-ae-001-what-a-skewed-column-costs.md`
Q2 and R3. One relation carries four int64 columns under test, each value's
row count exact (largest remainder), never drawn, so a share is known without
a COUNT:

    st   status:  value 1 on 95 %, 2 on 4 %, 3 on 1 %
    zp   Zipf, s = 1, over 1,000 values (13.4 % down to 0.013 %)
    un   uniform over 100 values: 1 % each, where the planner's 0.01 is right
    ld   a ladder, to place the crossover: values 1 to 8 on 0.01, 0.03, 0.1,
         0.3, 1, 3, 10 and 30 %, value 9 on the rest (55.56 %)

Layouts: `scattered` shuffles each column over the tuple key on its own;
`clustered` lays each value's rows in one run along it. Widths: `narrow` is
the six int64 columns, `wide` adds `pad char(200)`.

`doubled=True` appends a second block of `n` rows of the same distribution
and layout after the first, which is left as it was: H5's grown relation. A
clustered relation then holds each value in two runs.
"""
import random

STATUS = [0.95, 0.04, 0.01]
LADDER = [0.0001, 0.0003, 0.001, 0.003, 0.01, 0.03, 0.10, 0.30, 0.5556]
ZIPF_VALUES = 1000
UNIFORM_VALUES = 100
_HARMONIC = sum(1.0 / r for r in range(1, ZIPF_VALUES + 1))

SHARES = {
    "st": STATUS,
    "zp": [1.0 / r / _HARMONIC for r in range(1, ZIPF_VALUES + 1)],
    "un": [1.0 / UNIFORM_VALUES] * UNIFORM_VALUES,
    "ld": LADDER,
}
COLUMNS = tuple(SHARES)
LAYOUTS = ("scattered", "clustered")
WIDTHS = ("narrow", "wide")
KINDS = ("BTREE", "HEAP")
PAD = 200


def value_counts(column, n):
    """Rows of each value (value v at index v - 1), summing to `n`."""
    exact = [s * n for s in SHARES[column]]
    out = [int(x) for x in exact]
    by_remainder = sorted(range(len(exact)), key=lambda i: (out[i] - exact[i], i))
    for i in by_remainder[:n - sum(out)]:
        out[i] += 1
    return out


def column_values(column, n, layout, seed, doubled=False):
    """The column in tuple key order."""
    out = []
    for block in range(2 if doubled else 1):
        part = [v for v, k in enumerate(value_counts(column, n), 1) for _ in range(k)]
        if layout == "scattered":
            random.Random(f"{seed}/{column}/{block}").shuffle(part)
        out += part
    return out


def rows(n, layout, seed=7, doubled=False):
    """`(id, st, zp, un, ld, v)` in tuple key order, ids from 1."""
    cols = [column_values(c, n, layout, seed, doubled) for c in COLUMNS]
    return [(i, *vals, i * 7) for i, vals in enumerate(zip(*cols), 1)]


def create(conn, table, kind, width):
    pad = f", pad char({PAD})" if width == "wide" else ""
    cols = ", ".join(f"{c} int64" for c in COLUMNS)
    conn.execute(f"CREATE TABLE {table} (id int64 PRIMARY KEY, {cols}, v int64{pad}) {kind}")


def load(conn, table, data, width, batch=500):
    tail = f",'{'x' * PAD}')" if width == "wide" else ")"
    for i in range(0, len(data), batch):
        conn.execute(f"INSERT INTO {table} VALUES " + ",".join(
            "(" + ",".join(map(str, r)) + tail for r in data[i:i + batch]))


def index(conn, table):
    for c in COLUMNS:
        conn.execute(f"CREATE INDEX {table}_{c} ON {table} ({c})")


if __name__ == "__main__":
    for name in COLUMNS:
        for size in (10_000, 100_000, 1_000_000):
            c = value_counts(name, size)
            assert sum(c) == size and min(c) > 0, (name, size)
            print(f"{name} n={size}: values={len(c)} largest={max(c)} smallest={min(c)}")
    base, grown = rows(10_000, "clustered"), rows(10_000, "clustered", doubled=True)
    assert grown[:10_000] == base and len(grown) == 20_000
