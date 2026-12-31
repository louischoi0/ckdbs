#!/usr/bin/env python3
"""PLAN-AE-002-S4: does the advice name the better arm (H3), and does the plan it
gives, issued as given, serve a mis-served statement (H5)?

`one`: the relations of PLAN-AE-001-S1, on this binary. Every column is gathered
by the engine's own sample; `SELECT id, x, v FROM t WHERE x = v` is timed unforced
and by each forced arm, adjacent blocks, their order rotated, `--reps` times, and
`ADVISE PLAN` asked for each value. Where the walk is 15 % the better, the plan it
answers with is created as given, the statement timed again beside the forced
walk, and every value of the column checked for its arm. The last repeat keeps its waits.

`joins`: the relations of PLAN-AE-001-S2, `pair` and `single`. Nothing is timed: the
order advised is looked up among that stage's measured p50s (`s2.json`), and the
plan, issued as given, must run it.

    plan_ae_002_s4.py --bin kds_server --workdir D --out F.json [--only one,joins] | --report F.json
"""
import argparse
import json
import os
import re
import statistics
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import plan_ae_001_data as data  # noqa: E402
import plan_ae_001_s1 as s1  # noqa: E402
import plan_ae_001_s2 as s2  # noqa: E402
from plan_ae_001_arms import WALKS, analyze, fetch, step_line  # noqa: E402

S2_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                       "../bench/v3.7.9/archive/plan-ae-001-s2/s2.json")
VALUES = {"st": (1, 2, 3), "ld": range(1, 10), "zp": (1, 2, 3, 4, 5, 10, 100, 1000), "un": (50,)}
RELATIONS = [("n10k", 10_000, "BTREE", "scattered", "narrow"), ("n100k", 100_000, "BTREE", "scattered", "narrow"),
             ("clustered", 100_000, "BTREE", "clustered", "narrow"), ("heap", 100_000, "HEAP", "scattered", "narrow"),
             ("wide", 100_000, "BTREE", "scattered", "wide"), ("n1m", 1_000_000, "BTREE", "scattered", "narrow")]
BAR = 1.15


def gather(conn, tables, columns):
    for t in tables:
        conn.execute(f"GATHER STATISTICS ON {t} ALL COLUMNS")
    end = time.time() + 60
    while time.time() < end:
        got = fetch(conn, "SELECT name, column, leaves_read, leaves FROM sys.column_statistics WHERE state = 'published'")
        if len(got) >= columns:
            time.sleep(1.5)  # the steward's step puts them in the planner's snapshot
            return [[str(x) for x in r] for r in got]
        time.sleep(0.1)
    raise SystemExit("the gather did not end: " + str(fetch(conn, "SELECT * FROM sys.statistics_gathers")))


def advise(conn, sql):
    _, reply, error = conn.fetch("ADVISE PLAN FOR " + sql)
    if error is not None or not reply.startswith("ADVISED PLAN"):
        raise SystemExit(f"refused: {sql}: {error or reply}")
    at = reply.find(" plan=CREATE PLAN ")
    return reply, reply[at + 6:] if at >= 0 else None


def one(a, result):
    for name, n, kind, layout, width in RELATIONS:
        server = dk_close.Server(a.bin, a.workdir, name, 25560, 1, [s1.SERVER_CPU], frames=s1.LOAD_FRAMES,
                                 extra_conf="statistics_update = manual\n")
        try:
            conn = s1.Client(server.port)
            data.create(conn, "t", kind, width)
            data.load(conn, "t", data.rows(n, layout), width)
            data.index(conn, "t")
            out = {"rows": n, "host": dk_close.host_state(), "cells": {}}
            result["one"][name] = out
            out["statistics"] = gather(conn, ["t"], 6)
            cells = [(c, v, v, 0) for c, vs in VALUES.items() for v in vs]
            for i, cell in enumerate(cells):
                due = s1.matched(cell, n)
                took = sum(sum(s1.run_calls(conn, s1.statement("t", cell, x), 2, due)[1:]) for x in ("index", "scan")) / 2
                calls = max(5, min(2000, int(a.block_s / took)))
                reply, plan = advise(conn, s1.statement("t", cell, "none"))
                here = out["cells"][s1.cell_name(cell)] = {"matched": due, "advice": reply, "blocks": []}
                for rep in range(a.reps):
                    arms = s1.ARMS[(rep + i) % 3:] + s1.ARMS[:(rep + i) % 3]
                    for arm in arms:
                        got, _ = s1.block(server, conn, s1.statement("t", cell, arm), calls, due, rep == a.reps - 1)
                        here["blocks"].append({"rep": rep, "arm": arm, **got})
                p50 = {x: statistics.median(b["p50"] for b in here["blocks"] if b["arm"] == x) for x in s1.ARMS}
                here["p50"] = p50
                if p50["none"] < BAR * p50["scan"]:
                    continue
                here["issued"] = plan
                if plan is None:
                    continue
                conn.execute(plan)
                for rep in range(a.reps):
                    for arm in ("none", "scan") if rep % 2 else ("scan", "none"):
                        got, _ = s1.block(server, conn, s1.statement("t", cell, arm), calls, due, False)
                        here["blocks"].append({"rep": rep, "arm": "planned" if arm == "none" else "scan2", **got})
                here["p50"].update({x: statistics.median(b["p50"] for b in here["blocks"] if b["arm"] == x)
                                    for x in ("planned", "scan2")})
                here["arms_under_plan"] = {
                    v: "scan" if step_line(analyze(conn, s1.statement("t", (cell[0], v, v, 0), "none")), 0).split()[2]
                    in WALKS else "index" for v in VALUES[cell[0]]}
                conn.execute("DROP PLAN " + plan.split()[2])
            conn.close()
        finally:
            server.stop()
        say(a, f"{name} done")


def joins(a, result):
    with open(S2_JSON) as f:
        archive = json.load(f)["relations"]
    for name, n, design, todo, _, _ in s2.RELATIONS:
        server = dk_close.Server(a.bin, a.workdir, name, 25560, 1, [s1.SERVER_CPU], frames=s1.LOAD_FRAMES,
                                 extra_conf="statistics_update = manual\n")
        try:
            conn = s1.Client(server.port)
            s2.load(conn, s2.generate(n, 7), design)
            gather(conn, "tcg", 11)
            out = result["joins"][name] = {}
            for cell in todo:
                reply, plan = advise(conn, s2.query(cell))
                order = "".join(re.search(r" order=\(([^)]*)\)", reply).group(1).split(", "))
                conn.execute(plan)
                ran = s2.ran(analyze(conn, s2.query(cell)))[0]
                conn.execute("DROP PLAN " + plan.split()[2])
                if ran != order:
                    raise SystemExit(f"the plan does not run the order advised: {reply}: {ran}")
                old = archive[name]["cells"][s2.cell_name(cell)]
                out[s2.cell_name(cell)] = {"advice": reply, "order": order,
                                           "p50": {k: v["p50"] for k, v in old["pooled"].items()}, "cut": old["cut"]}
            conn.close()
        finally:
            server.stop()
        say(a, f"{name} done")


def say(a, line):
    print(time.strftime("%T", time.gmtime()), line, flush=True)
    if a.heartbeat:
        with open(a.heartbeat, "a") as f:
            f.write(line + "\n")


def report(path):
    with open(path) as f:
        d = json.load(f)
    print("== one relation: p50 in us; `named` is the cheaper arm by price, `pin` what the plan runs the value by")
    for name, r in d["one"].items():
        for cell, c in r["cells"].items():
            p = c["p50"]
            price = {k: float(v) for k, v in re.findall(r"(INDEX|SCAN)[^,)]* price=(\d+)", c["advice"])}
            named = "scan" if price["SCAN"] < price["INDEX"] else "index"
            best = "scan" if p["scan"] < p["index"] else "index"
            apart = max(p["scan"], p["index"]) / min(p["scan"], p["index"])
            wrong = "WRONG" if apart >= BAR and named != best else ""
            issued = f" planned {p['planned']:.0f} vs scan {p['scan2']:.0f} = {p['planned'] / p['scan2']:.2f}" if "planned" in p else (
                " NO PLAN" if "issued" in c else "")
            print(f"{name:10} {cell:8} {100 * c['matched'] / r['rows']:7.3f}% none {p['none']:9.1f} index {p['index']:9.1f} scan {p['scan']:9.1f}"
                  f" apart {apart:6.2f} best {best:5} named {named:5} {wrong}{issued}")
    print("== joins: S2's p50 of the order advised, over its best order and its best arm")
    for name, r in d["joins"].items():
        for cell, c in r.items():
            orders = {k: v for k, v in c["p50"].items() if "+" not in k and k != "none"}
            mine = orders.get(c["order"])
            best = min(orders, key=orders.get)
            low = min(c["p50"].values())
            text = "cut by S2" if mine is None else (
                f"{mine:.0f} / {orders[best]:.0f} = {mine / orders[best]:.2f}; best arm {mine / low:.2f}; "
                f"captured {c['p50']['none'] / orders[best]:.2f}{'  WRONG' if mine >= BAR * orders[best] else ''}")
            print(f"{name:12} {cell:14} advised {c['order']:4} best {best:4} {text}")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--bin")
    ap.add_argument("--workdir")
    ap.add_argument("--out")
    ap.add_argument("--only", default="joins,one")
    ap.add_argument("--reps", type=int, default=3)
    ap.add_argument("--block-s", type=float, default=0.1)
    ap.add_argument("--heartbeat")
    ap.add_argument("--report")
    a = ap.parse_args()
    if a.report:
        return report(a.report)
    os.sched_setaffinity(0, {s1.CLIENT_CPUS[0]})
    result = {"started": time.strftime("%F %T UTC", time.gmtime()), "one": {}, "joins": {}}
    for part in a.only.split(","):
        {"one": one, "joins": joins}[part](a, result)
        with open(a.out, "w") as f:
            json.dump(result, f, indent=1)
    result["ended"] = time.strftime("%F %T UTC", time.gmtime())
    with open(a.out, "w") as f:
        json.dump(result, f, indent=1)


if __name__ == "__main__":
    main()
