#!/usr/bin/env python3
"""PLAN-AE-001-S4: does an index walk that stops at its LIMIT remove S1's loss?

S1 found the index arm collecting a value's every entry before it returns ten
rows, and named a walk that stops (`docs/spec/index.md` IX8c), which the engine
takes for `ORDER BY id LIMIT 10` over an index pinned whole. Four arms a cell,
by S1's method and functions (`plan_ae_001_s1.py`: a fresh server and load a
round, adjacent blocks, the order rotated, the last round sampled):

    plain         WHERE c = v LIMIT 10, no clause: what the engine does today
    scan          the same, PLAN STRICT (ACCESS t SCAN)
    ordered       WHERE c = v ORDER BY id LIMIT 10, no clause
    ordered-scan  the same, PLAN STRICT (ACCESS t SCAN)

A plain reply must be ten rows of the generated data's; an ordered one exactly
the first ten by id, in order (R6). The arm run and its counts are kept from
`ANALYZE`. Each round loads a placement of its own.

    plan_ae_001_s4.py --bin kds_server --workdir D --out OUT.json [--heartbeat F]
    plan_ae_001_s4.py --report OUT.json
"""
import argparse
import collections
import json
import os
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import plan_ae_001_data as data  # noqa: E402
import plan_ae_001_s1 as s1  # noqa: E402

ARMS = ("plain", "scan", "ordered", "ordered-scan")
BAR = 1.15
VALUES = [("st", 1), ("st", 2), ("st", 3), ("ld", 1), ("ld", 3), ("ld", 4), ("ld", 5), ("ld", 7),
          ("zp", 1), ("zp", 1000), ("un", 50)]
# name, rows, kind, layout, least calls a block
RELATIONS = [
    ("n10k", 10_000, "BTREE", "scattered", 30),
    ("n100k", 100_000, "BTREE", "scattered", 30),
    ("clustered", 100_000, "BTREE", "clustered", 30),
    ("heap", 100_000, "HEAP", "scattered", 30),
    ("n1m", 1_000_000, "BTREE", "scattered", 10),
]


def statement(cell, arm):
    column, value = cell
    return (f"SELECT id, {column}, v FROM t WHERE {column} = {value}"
            + (" ORDER BY id" if arm.startswith("ordered") else "") + f" LIMIT {s1.LIMIT}"
            + (" PLAN STRICT (ACCESS t SCAN)" if arm.endswith("scan") else ""))


def verify(conn, cell, rows):
    column, value = cell
    at = 1 + data.COLUMNS.index(column)
    truth = [(r[0], r[at], r[5]) for r in rows if r[at] == value]
    whole, due, out = set(truth), min(s1.LIMIT, len(truth)), {}
    for arm in ARMS:
        sql = statement(cell, arm)
        lines = s1.analyze(conn, sql)
        step = s1.step_line(lines, 0)
        took = step.split()[2]
        wanted = s1.WALKS if arm.endswith("scan") else s1.INDEXED
        if took not in wanted or any("clause_declined" in x for x in lines):
            raise SystemExit(f"arm not taken: {sql}: {lines}")
        _, got, _, _ = conn.execute(sql)
        reply = [tuple(int.from_bytes(v, "little", signed=True) for v in r) for r in got]
        good = (reply == truth[:due] if arm.startswith("ordered")
                else len(reply) == due == len(set(reply)) and set(reply) <= whole)
        if not good:
            raise SystemExit(f"[quiet-wrong] {sql}: {reply}, {truth[:due]} due")
        out[arm] = {"took": took, "analyze": lines,
                    **{k: s1.field(step, k) for k in ("examined", "pages", "index_scanned")}}
    return out


def run(a):
    os.sched_setaffinity(0, {s1.CLIENT_CPUS[0]})
    begun = time.time()
    result = {"started": time.strftime("%F %T UTC", time.gmtime()), "relations": {}, "not_run": []}
    for name, n, kind, layout, least in RELATIONS:
        if a.only and name not in a.only.split(","):
            continue
        if time.time() - begun > a.budget_s:
            result["not_run"].append(name)
            continue
        out = {"rows": n, "kind": kind, "layout": layout, "host": [], "load_s": [], "cells": {
            f"{c}={v}": {"matched": data.value_counts(c, n)[v - 1], "verify": [], "blocks": []}
            for c, v in VALUES}}
        result["relations"][name] = out
        calls, pooled = {}, collections.defaultdict(list)
        for r in range(s1.ROUNDS):
            rows = data.rows(n, layout, seed=7 + r)
            out["host"].append(dk_close.host_state())
            server = dk_close.Server(a.bin, a.workdir, name, 25560, 1, [s1.SERVER_CPU], frames=s1.LOAD_FRAMES)
            try:
                conn = s1.Client(server.port)
                t0 = time.time()
                data.create(conn, "t", kind, "narrow")
                data.load(conn, "t", rows, "narrow")
                data.index(conn, "t")
                out["load_s"].append(round(time.time() - t0, 2))
                sampled = r == s1.ROUNDS - 1
                if sampled:
                    conn.execute("SET ASH INTERVAL_MS 100")
                for i, cell in enumerate(VALUES):
                    key = f"{cell[0]}={cell[1]}"
                    home = out["cells"][key]
                    due = min(s1.LIMIT, home["matched"])
                    home["verify"].append(verify(conn, cell, rows))
                    for arm in ARMS:
                        if r == 0:  # a block's calls are an arm's own, the same every round
                            took = s1.run_calls(conn, statement(cell, arm), 3, due)[1:]
                            calls[key, arm] = max(least, min(3000, int(a.block_s / (sum(took) / 2))))
                    shift = (r + i) % len(ARMS)
                    for arm in ARMS[shift:] + ARMS[:shift]:
                        got, lats = s1.block(server, conn, statement(cell, arm), calls[key, arm], due, sampled)
                        pooled[key, arm] += lats
                        home["blocks"].append({"round": r, "arm": arm, **got})
                conn.close()
            finally:
                server.stop()
            line = f"{time.strftime('%T', time.gmtime())} {name} round {r}, {time.time() - begun:.0f} s in"
            print(line, flush=True)
            if a.heartbeat:
                with open(a.heartbeat, "a") as f:
                    f.write(line + "\n")
        for (key, arm), lats in pooled.items():
            out["cells"][key].setdefault("pooled", {})[arm] = {"ops": len(lats), **s1.summary(lats)}
        out["host"].append(dk_close.host_state())
        result["ended"] = time.strftime("%F %T UTC", time.gmtime())
        with open(a.out, "w") as f:
            json.dump(result, f, indent=1)
    print("not run:", result["not_run"] or "none")


def report(path):
    with open(path) as f:
        result = json.load(f)
    print(result["started"], "to", result["ended"], "not run:", result["not_run"] or "none")
    waits, ash, disk = collections.Counter(), collections.Counter(), 0
    for name, rel in result["relations"].items():
        print(f"\n== {name}: {rel['rows']} rows, {rel['kind']}, {rel['layout']}; load average "
              f"{rel['host']}")
        for key, cell in rel["cells"].items():
            print(f"{key} ({100 * cell['matched'] / rel['rows']:.3g} %)")
            rounds = {arm: [b for b in cell["blocks"] if b["arm"] == arm] for arm in ARMS}
            for arm in ARMS:
                p, v = cell["pooled"][arm], cell["verify"]
                print(f"  {arm:12} {v[0][arm]['took']:10} index_scanned "
                      f"{[x[arm]['index_scanned'] for x in v]} examined {[x[arm]['examined'] for x in v]} "
                      f"ops {p['ops']} p0 {p['p0']} p25 {p['p25']} p50 {p['p50']} p95 {p['p95']} p99 {p['p99']} "
                      f"qps {sorted(b['qps'] for b in rounds[arm])[1]:.0f} "
                      f"server_us {sorted(b['server_us'] for b in rounds[arm])[1]:.1f}")
                disk += sum(b["read_bytes"] for b in rounds[arm])
                waits.update({k: x[1] for k, x in rounds[arm][-1]["waits"].items()})
                ash.update(rounds[arm][-1]["ash"])
            for x, y in (("plain", "ordered"), ("scan", "ordered"), ("ordered-scan", "ordered"), ("plain", "scan")):
                q = [c["p50"] / d["p50"] for c, d in zip(rounds[x], rounds[y])]
                word = f"{y} better" if min(q) >= BAR else f"{x} better" if max(q) <= 1 / BAR else "inside the bar"
                print(f"    {x} / {y}: {', '.join(f'{z:.3g}' for z in q)}  {word}")
    print("\ndevice bytes read in timed blocks:", disk)
    print("last round, us by event:", dict(waits.most_common(8)))
    print("last round, ASH samples:", dict(ash))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--report")
    ap.add_argument("--bin")
    ap.add_argument("--workdir")
    ap.add_argument("--out")
    ap.add_argument("--only")
    ap.add_argument("--heartbeat")
    ap.add_argument("--budget-s", type=float, default=600)
    ap.add_argument("--block-s", type=float, default=0.15)
    a = ap.parse_args()
    report(a.report) if a.report else run(a)


if __name__ == "__main__":
    main()
