#!/usr/bin/env python3
"""evprobe.py <port> <tools>: scenario 2's customer statement (loaded by
eqbench) under its captured order, then under the written order forced by a
plan; ANALYZE and cpu_us a call of each."""
import struct
import sys

sys.path.insert(0, sys.argv[2])
import kwp  # noqa: E402

SQL = ("SELECT s2_cargos.org_id, SUM(s2_freights.cbm) FROM s2_freights JOIN s2_cargos "
       "ON s2_freights.cargo_id = s2_cargos.id WHERE s2_cargos.org_id = ? GROUP BY s2_cargos.org_id")
c = kwp.Connection("127.0.0.1", int(sys.argv[1]))
p = lambda v: (kwp.T_INT64, 0, struct.pack("<q", v))


def stats(tag):
    _, rows, _, _ = c.execute(
        "SELECT calls, cpu_us, compile_us, shape_text FROM sys.statement_stats")
    for r in rows:
        if r[3] is None or not r[3].decode().startswith("SELECT s2_cargos.org_id"):
            continue
        calls = int.from_bytes(r[0], "little", signed=True)
        cpu = int.from_bytes(r[1], "little", signed=True)
        comp = int.from_bytes(r[2], "little", signed=True) if r[2] is not None else -1
        print(f"{tag}: calls={calls} cpu/call={cpu / calls:.1f} compile/call={comp / calls:.2f}")
    return rows


def analyze(tag):
    _, rows, _, _ = c.execute("ANALYZE " + SQL.replace("?", "5"))
    print(f"-- {tag} ANALYZE")
    for r in rows:
        print("  ", r[0].decode() if r[0] is not None else None)


def run(n):
    c.prepare("cs", SQL)
    for i in range(n):
        c.execute(None, [p(1 + i % 300)], statement="cs")


analyze("captured")
run(2000)
stats("captured, 2000")
c.execute("CREATE PLAN ev_written FOR " + SQL.replace("?", "5") +
          " VARIANT w ELSE ORDER (s2_freights, s2_cargos)")
analyze("written (plan)")
run(2000)
stats("captured 2000 + written 2000 (cumulative)")
