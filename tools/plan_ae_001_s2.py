#!/usr/bin/env python3
"""PLAN-AE-001-S2: a join filtered on a skewed column, every order forced, and the
order a fresh server captures.

`instructions/v3.7.0/workorder-plan-ae-001-what-a-skewed-column-costs.md` S2 (H3).
Three relations: `t` of `n` rows (the skewed columns `st`, `zp`, the control `un`,
of `plan_ae_001_data.py`, and `cu`, ten rows a customer), `c` of n / 10 customers
(`rg`, 100 values at 1 %) and `g` of 100 groups (`nm`, 100 values). Shapes:

    j1   t JOIN c              WHERE t.X = v
    j2   t JOIN c              WHERE t.X = v AND c.rg = 7
    j3   t JOIN c JOIN g       WHERE t.X = v AND g.nm = 7

So the planner's 0.01 is right for every column but the skewed one. Two index
designs, since which index enters `t` decides what an order costs:

    single   t (cu), t (st), t (zp), t (un)
    pair     t (cu, st), t (cu, zp), t (cu, un), t (st), t (zp), t (un)

Arms: `none`; every order (`PLAN STRICT (ORDER (...))`, its access the
engine's); `+scan`, the first t-first order with t walked; and on `single` a
`+cu` arm of the c-first orders, `ACCESS t INDEX t_cu`, since the ladder gives a
literal's index precedence over the join key's (`docs/spec/index.md` 8a). An arm
that would touch more than `WORK` rows is not timed and is named.

`--capture` times nothing: one fresh server a capture, from one loaded volume that
never ran a join, first on a hot value or on a rare one, asked again `soon` (priors
published, no posterior) or `late` (after the steward folded the first run).

    plan_ae_001_s2.py --bin kds_server --workdir D --out OUT.json [--capture] [--only R,..]
"""
import argparse
import collections
import json
import os
import random
import shutil
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dk_close  # noqa: E402
import plan_ae_001_data as data  # noqa: E402
import plan_ae_001_s1 as s1  # noqa: E402
from plan_ae_001_arms import analyze, fetch  # noqa: E402

ROUNDS, FANOUT, GROUPS, GROUP = 3, 10, 100, 7
SKEWED = ("st", "zp", "un")
WORK = 2_000_000
ORDERS = {"j1": ("tc", "ct"), "j2": ("tc", "ct"), "j3": ("tcg", "tgc", "ctg", "cgt", "gct", "gtc")}


def cells(shape, values, limits=(0,)):
    return [(shape, x, v, lim) for x, v in values for lim in limits]


ALL = [("st", 1), ("st", 2), ("st", 3), ("zp", 1), ("zp", 10), ("zp", 100), ("zp", 1000), ("un", 50)]
ENDS = [("st", 1), ("st", 3), ("zp", 1), ("zp", 1000)]
FULL = (cells("j1", ENDS) + cells("j2", ALL) + cells("j3", ALL)
        + cells("j1", [("st", 1), ("st", 3)], (10,)) + cells("j2", [("st", 1), ("st", 3)], (10,)))
BIG = cells("j2", ENDS) + cells("j3", [("zp", 1000)])
SAT = cells("j2", ENDS)

# name, rows of t, design, cells, saturated cells, least calls a block
RELATIONS = [
    ("single-100k", 100_000, "single", FULL, SAT, 10),
    ("pair-100k", 100_000, "pair", FULL, SAT, 10),
    ("single-10k", 10_000, "single", FULL, [], 10),
    ("pair-10k", 10_000, "pair", FULL, [], 10),
    ("single-1m", 1_000_000, "single", BIG, [], 5),
    ("pair-1m", 1_000_000, "pair", BIG, [], 5),
]


def generate(n, seed):
    rng = random.Random(f"{seed}/join")
    customers = n // FANOUT
    cu = [1 + i % customers for i in range(n)]
    rg = [1 + i % GROUPS for i in range(customers)]
    nm = list(range(1, GROUPS + 1))
    for x in (cu, rg, nm):
        rng.shuffle(x)
    cols = [data.column_values(x, n, "scattered", seed) for x in SKEWED]
    return {"t": [(i, *r, i * 7) for i, r in enumerate(zip(cu, *cols), 1)],
            "c": [(i, r, i * 3) for i, r in enumerate(rg, 1)],
            "g": [(i, r) for i, r in enumerate(nm, 1)]}


def load(conn, rows, design):
    conn.execute("CREATE TABLE g (id int64 PRIMARY KEY, nm int64) BTREE")
    conn.execute("CREATE TABLE c (id int64 PRIMARY KEY, rg int64, v int64) BTREE")
    conn.execute("CREATE TABLE t (id int64 PRIMARY KEY, cu int64, st int64, zp int64, un int64, v int64) BTREE")
    for name, part in rows.items():
        for i in range(0, len(part), 500):
            conn.execute(f"INSERT INTO {name} VALUES " + ",".join(
                "(" + ",".join(map(str, r)) + ")" for r in part[i:i + 500]))
    conn.execute("CREATE INDEX c_rg ON c (rg)")
    if design == "single":
        conn.execute("CREATE INDEX t_cu ON t (cu)")
    else:
        for x in SKEWED:
            conn.execute(f"CREATE INDEX t_cu_{x} ON t (cu, {x})")
    for x in SKEWED:
        conn.execute(f"CREATE INDEX t_{x} ON t ({x})")


def cell_name(cell):
    shape, x, v, limit = cell
    return f"{shape} {x}={v}" + (f" L{limit}" if limit else "")


def query(cell):
    shape, x, v, limit = cell
    return ("SELECT t.id, t.v, c.v FROM t JOIN c ON t.cu = c.id"
            + (" JOIN g ON c.rg = g.id" if shape == "j3" else "") + f" WHERE t.{x} = {v}"
            + {"j1": "", "j2": f" AND c.rg = {GROUP}", "j3": f" AND g.nm = {GROUP}"}[shape]
            + (f" LIMIT {limit}" if limit else ""))


def touched(cell, arm, n, design):
    """Rows and entries an arm reads, without a LIMIT's stop: what `WORK` bounds."""
    shape, x, v, limit = cell
    m, customers = data.value_counts(x, n)[v - 1], n // FANOUT
    order = arm.split("+")[0]
    if order[0] == "t":
        return (n if arm.endswith("scan") else m) + m * (GROUPS if order == "tgc" else 1)
    if order == "gtc":
        return GROUPS + 2 * m
    outer = customers if shape == "j1" or order == "ctg" else customers // GROUPS
    walked = customers if order != "gct" else GROUPS
    literal = design == "single" and not arm.endswith("+cu")
    return walked + outer * (m if literal else FANOUT)


def arms_of(cell, n, design):
    shape = cell[0]
    out = list(ORDERS[shape]) + [ORDERS[shape][0] + "+scan"]
    if design == "single":
        out += [{"j1": "ct", "j2": "ct", "j3": "gct"}[shape] + "+cu"]
    return ["none"] + [a for a in out if touched(cell, a, n, design) <= WORK]


def statement(cell, arm):
    if arm == "none":
        return query(cell)
    order, _, pin = arm.partition("+")
    pin = {"": "", "scan": " ACCESS t SCAN", "cu": " ACCESS t INDEX t_cu"}[pin]
    return query(cell) + f" PLAN STRICT (ORDER ({', '.join(order)}){pin})"


def ran(lines):
    """The relations in the order they ran, and each step's access kind."""
    steps = [x.split(" opens=")[0].split() for x in lines if x.startswith("step ") and " opens=" in x]
    return "".join(s[-1] for s in steps), [s[2] for s in steps]


def planned(lines):
    return next((x for x in lines if x.startswith("planned ")), None)


def truth_of(cell, rows):
    shape, x, v, _ = cell
    at = 2 + SKEWED.index(x)
    group = GROUP
    if shape == "j3":
        group = next(i for i, nm in rows["g"] if nm == GROUP)
    rg = {i: (r, w) for i, r, w in rows["c"]}
    return {(r[0], r[5], rg[r[1]][1]) for r in rows["t"]
            if r[at] == v and (shape == "j1" or rg[r[1]][0] == group)}


def verify(conn, cell, arms, truth):
    """R6 and the arms: each reply the generated data's join, each order the one asked for."""
    limit, out = cell[3], {}
    due = min(limit, len(truth)) if limit else len(truth)
    for arm in arms:
        sql = statement(cell, arm)
        lines = analyze(conn, sql)
        order, kinds = ran(lines)
        if arm != "none" and (order != arm.split("+")[0] or any("clause_declined" in x for x in lines)):
            raise SystemExit(f"order not taken: {sql}: {lines}")
        if arm.endswith("+scan") and kinds[0] not in s1.WALKS:
            raise SystemExit(f"arm not taken: {sql}: {lines}")
        _, got, _, _ = conn.execute(sql)
        reply = [tuple(int.from_bytes(v, "little", signed=True) for v in r) for r in got]
        if len(reply) != due or len(set(reply)) != due or not set(reply) <= truth:
            raise SystemExit(f"[quiet-wrong] {sql}: {len(reply)} rows, {due} due")
        out[arm] = {"order": order, "steps": [x for x in lines if x.startswith("step ") and " opens=" in x],
                    "planned": planned(lines)}
    return out


def settle(conn, cell):
    """Runs `cell` until its shape's order is captured; the `ANALYZE` lines on the way."""
    seen = []
    for _ in range(100):
        line = planned(analyze(conn, query(cell)))
        seen.append(line)
        if line and "order=captured" in line:
            return seen
        time.sleep(0.02)
    raise SystemExit(f"never captured: {query(cell)}: {seen[-1]}")


def priors(conn):
    out = {}
    for name in "tcg":
        got = fetch(conn, f"SELECT est_rows FROM sys.relation_stats WHERE name = '{name}'")
        out[name] = got[0][0] if got else None
    return out


def measure(a, result):
    begun = time.time()
    for name, n, design, todo, sat, least in RELATIONS:
        if a.only and name not in a.only.split(","):
            continue
        if time.time() - begun > a.budget_s:
            result["not_run"].append(name)
            continue
        plan = [(c, cell_name(c), arms_of(c, n, design)) for c in todo]
        out = {"rows": n, "design": design, "host": [], "load_s": [], "captured": [],
               "cells": {k: {"matched": data.value_counts(c[1], n)[c[2] - 1], "limit": c[3], "blocks": [],
                             "checks": [], "due": [],
                             "cut": {x: touched(c, x, n, design) for x in ORDERS[c[0]] if x not in arms}}
                         for c, k, arms in plan},
               "sat": {cell_name(c): {"blocks": []} for c in sat}}
        result["relations"][name] = out
        pooled, calls = collections.defaultdict(list), {}
        for r in range(ROUNDS):
            rows = generate(n, 7 + r)
            truths = {k: truth_of(c, rows) for c, k, _ in plan}
            out["host"].append(dk_close.host_state())
            server = dk_close.Server(a.bin, a.workdir, name, 25560, 1, [s1.SERVER_CPU], frames=s1.LOAD_FRAMES)
            try:
                conn = s1.Client(server.port)
                t0 = time.time()
                load(conn, rows, design)
                out["load_s"].append(round(time.time() - t0, 2))
                # Each shape's order captured before anything is timed, on its last (rarest) value.
                rarest = {(c[0], c[1], c[3]): c for c in todo}
                out["captured"].append({cell_name(c): settle(conn, c)[-2:] for c in rarest.values()})
                if r == ROUNDS - 1:
                    conn.execute("SET ASH INTERVAL_MS 100")
                for i, (cell, key, arms) in enumerate(plan):
                    truth = truths[key]
                    due = min(cell[3], len(truth)) if cell[3] else len(truth)
                    out["cells"][key]["due"].append(due)
                    if r == 0 or n <= 100_000:
                        out["cells"][key]["checks"].append(verify(conn, cell, arms, truth))
                    if r == 0:
                        for arm in arms:
                            took = s1.run_calls(conn, statement(cell, arm), 3, due)[1:]
                            calls[key, arm] = max(least, min(2000, int(a.block_s / (sum(took) / 2))))
                    shift = (r + i) % len(arms)
                    for arm in arms[shift:] + arms[:shift]:
                        got, lats = s1.block(server, conn, statement(cell, arm), calls[key, arm], due,
                                             r == ROUNDS - 1)
                        pooled[key, arm] += lats
                        out["cells"][key]["blocks"].append({"round": r, "arm": arm, **got})
                for i, cell in enumerate(sat):
                    key = cell_name(cell)
                    arms = [x for x in arms_of(cell, n, design) if x != "none"]
                    shift = (r + i) % len(arms)
                    for arm in arms[shift:] + arms[:shift]:
                        got, lats = s1.sat_block(server, statement(cell, arm), max(least, calls[key, arm] // 2),
                                                 len(truths[key]))
                        pooled["sat " + key, arm] += lats
                        out["sat"][key]["blocks"].append({"round": r, "arm": arm, **got})
                out["priors"] = priors(conn)
                conn.close()
            finally:
                server.stop()
            say(a, f"{name} round {r} load {out['load_s'][-1]} s, {time.time() - begun:.0f} s in")
        for (key, arm), lats in pooled.items():
            home = out["sat"][key[4:]] if key.startswith("sat ") else out["cells"][key]
            home.setdefault("pooled", {})[arm] = {"ops": len(lats), **s1.summary(lats)}
        save(a, result)


def reopen(a, pristine, name):
    """A server over a copy of the loaded volume."""
    server = dk_close.Server.__new__(dk_close.Server)
    server.dir, server.port = os.path.join(a.workdir, name), 25560
    shutil.rmtree(server.dir, ignore_errors=True)
    subprocess.run(["cp", "-r", "--reflink=auto", pristine, server.dir], check=True)
    conf = os.path.join(server.dir, "dk.conf")
    with open(conf) as f:
        text = f.read().replace(pristine, server.dir)
    with open(conf, "w") as f:
        f.write(text)
    server.err = open(os.path.join(server.dir, "dk.stderr"), "w")
    server.proc = subprocess.Popen([a.bin, "--config", conf], stdout=server.err, stderr=subprocess.STDOUT)
    deadline = time.time() + 30
    while True:
        try:
            return server, s1.Client(server.port)
        except OSError:
            if time.time() > deadline or server.proc.poll() is not None:
                raise SystemExit("the copy did not mount")
            time.sleep(0.02)


def plan_meta(conn):
    fields, rows, tag, _ = conn.execute("SHOW META")
    meta = dk_close.sys_meta.from_rows(rows, tag)
    return {k: meta.get("plan_stats_" + k) for k in ("generation", "relations", "posteriors")}


CAPTURES = [("j1", "st", 0), ("j2", "st", 0), ("j3", "st", 0), ("j1", "zp", 0), ("j2", "zp", 0),
            ("j3", "zp", 0), ("j1", "st", 10), ("j2", "st", 10)]
VALUES = {"st": (1, 3), "zp": (1, 1000)}


def capture(a, result):
    result["captures"] = []
    for name, n, design in (("single-100k", 100_000, "single"), ("pair-100k", 100_000, "pair"),
                            ("single-10k", 10_000, "single"), ("pair-10k", 10_000, "pair")):
        if a.only and name not in a.only.split(","):
            continue
        rows = generate(n, 7)
        server = dk_close.Server(a.bin, a.workdir, "load", 25560, 1, [s1.SERVER_CPU], frames=s1.LOAD_FRAMES)
        conn = s1.Client(server.port)
        load(conn, rows, design)
        conn.close()
        server.proc.terminate()
        server.proc.wait(60)
        pristine = os.path.join(a.workdir, "pristine")
        shutil.rmtree(pristine, ignore_errors=True)
        os.rename(server.dir, pristine)
        conf = os.path.join(pristine, "dk.conf")
        with open(conf) as f:
            text = f.read().replace(server.dir, pristine)
        with open(conf, "w") as f:
            f.write(text)
        for shape, x, limit in CAPTURES:
            for heat, value in zip(("hot", "rare"), VALUES[x]):
                for when, wait in (("soon", 0.06), ("late", 2.6)):
                    cell = (shape, x, value, limit)
                    server, conn = reopen(a, pristine, "copy")
                    try:
                        row = {"relation": name, "cell": cell_name(cell), "first": heat, "when": when,
                               "before": plan_meta(conn)}
                        first = analyze(conn, query(cell))
                        row["blind"] = {"planned": planned(first), "order": ran(first)[0]}
                        time.sleep(wait)
                        row["then"] = plan_meta(conn)
                        row["priors"] = priors(conn)
                        row["lines"] = settle(conn, cell)
                        row["after"] = plan_meta(conn)
                        row["captured"] = {}
                        for v in VALUES[x]:
                            lines = analyze(conn, query((shape, x, v, limit)))
                            row["captured"][v] = [planned(lines), *ran(lines)]
                        result["captures"].append(row)
                        conn.close()
                    finally:
                        server.stop()
            say(a, f"capture {name} {shape} {x} L{limit}")
        shutil.rmtree(pristine, ignore_errors=True)
        save(a, result)


def say(a, line):
    line = f"{time.strftime('%T', time.gmtime())} {line}"
    print(line, flush=True)
    if a.heartbeat:
        with open(a.heartbeat, "a") as f:
            f.write(line + "\n")


def save(a, result):
    with open(a.out, "w") as f:
        json.dump(result, f, indent=1)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--bin", required=True)
    ap.add_argument("--workdir", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--budget-s", type=float, default=900)
    ap.add_argument("--block-s", type=float, default=0.15)
    ap.add_argument("--only", help="comma-separated relation names")
    ap.add_argument("--capture", action="store_true")
    ap.add_argument("--heartbeat")
    a = ap.parse_args()
    known = {r[0] for r in RELATIONS}
    if a.only and not set(a.only.split(",")) <= known:
        raise SystemExit(f"--only names no relation of {sorted(known)}")
    os.sched_setaffinity(0, {s1.CLIENT_CPUS[0]})
    result = {"started": time.strftime("%F %T UTC", time.gmtime()), "sessions": s1.SESSIONS,
              "relations": {}, "not_run": []}
    (capture if a.capture else measure)(a, result)
    result["ended"] = time.strftime("%F %T UTC", time.gmtime())
    save(a, result)
    print("not run:", result["not_run"] or "none")


if __name__ == "__main__":
    main()
