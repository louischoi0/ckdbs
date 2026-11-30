#!/usr/bin/env python3
"""Markdown tables for tools/fa_close.py's JSON: per-round CPU per statement and
statements per second by arm, B/A and A2/A per round, spread, percentiles.

    tools/fa_close_report.py fa-close-c1.json
"""
import json
import statistics as st
import sys

SHAPES = [("sel", "point SELECT by tuple key"), ("rng4", "index range, 4 rows"),
          ("rng100", "index range, 100 rows"), ("rng2000", "index range, 2,000 rows"),
          ("rng50000", "index range, 50,000 rows"), ("walk", "full walk SELECT, 0 rows"),
          ("ins", "autocommit INSERT"), ("upd", "autocommit point UPDATE"),
          ("del", "autocommit point DELETE"), ("updlist", "UPDATE by 64-key list"),
          ("walkupd", "walked UPDATE, 0 rows"), ("grp", "`group` point UPDATE")]
recs = json.load(open(sys.argv[1]))
rounds = sorted({r["round"] for r in recs})
by = {(r["round"], r["arm"]): r for r in recs}
arms = sorted({r["arm"] for r in recs})


def cell(rnd, arm, shape, key):
    return by[(rnd, arm)]["cells"][shape][key]


print("## summary: B/A CPU per statement\n")
print("| shape | rounds | B/A median | B/A min..max | A2/A median (control) | A2/A min..max | "
      "A min..max (us) | B min..max (us) | A2 min..max (us) | B/A of medians | verdict |")
print("|---|---|---|---|---|---|---|---|---|---|---|")
for sh, desc in SHAPES:
    ba = [cell(r, "B", sh, "cpu_us_per_stmt") / cell(r, "A", sh, "cpu_us_per_stmt") for r in rounds]
    ca = [cell(r, "A2", sh, "cpu_us_per_stmt") / cell(r, "A", sh, "cpu_us_per_stmt") for r in rounds]
    A = [cell(r, "A", sh, "cpu_us_per_stmt") for r in rounds]
    B = [cell(r, "B", sh, "cpu_us_per_stmt") for r in rounds]
    A2 = [cell(r, "A2", sh, "cpu_us_per_stmt") for r in rounds]
    mb, mc = st.median(ba), st.median(ca)
    pos = sum(1 for x in ba if x > 1)
    # outside noise: B's per-round ratios all one sign AND B's range does not overlap A's
    # AND the control's ratio is not as far from 1
    sep = min(B) > max(A) or max(B) < min(A)
    verdict = ("outside A's range" if sep else "inside A's range") + f"; B>A {pos}/{len(rounds)}"
    print(f"| {desc} | {len(rounds)} | {mb:.3f} | {min(ba):.3f}..{max(ba):.3f} | {mc:.3f} | "
          f"{min(ca):.3f}..{max(ca):.3f} | {min(A):.1f}..{max(A):.1f} | {min(B):.1f}..{max(B):.1f} | "
          f"{min(A2):.1f}..{max(A2):.1f} | {st.median(B) / st.median(A):.3f} | {verdict} |")

for sh, desc in SHAPES:
    print(f"\n### {desc} (`{sh}`)\n")
    n = cell(rounds[0], "A", sh, "count")
    print(f"{n:,} statements per arm per round. CPU per statement in microseconds of server on-CPU "
          "time (all server threads, `/proc/<pid>/task/*/schedstat`); statements per second is the "
          "client-observed rate.\n")
    print("| round | A cpu us/stmt | B cpu us/stmt | A2 cpu us/stmt | B/A cpu | A2/A cpu | "
          "A stmts/s | B stmts/s | A2 stmts/s | B/A stmts/s | load1 A / B / A2 |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for r in rounds:
        g = lambda a, k: cell(r, a, sh, k)
        print(f"| {r} | {g('A','cpu_us_per_stmt'):.2f} | {g('B','cpu_us_per_stmt'):.2f} | "
              f"{g('A2','cpu_us_per_stmt'):.2f} | {g('B','cpu_us_per_stmt') / g('A','cpu_us_per_stmt'):.3f} | "
              f"{g('A2','cpu_us_per_stmt') / g('A','cpu_us_per_stmt'):.3f} | "
              f"{g('A','stmts_per_s'):,.0f} | {g('B','stmts_per_s'):,.0f} | {g('A2','stmts_per_s'):,.0f} | "
              f"{g('B','stmts_per_s') / g('A','stmts_per_s'):.3f} | "
              f"{by[(r,'A')]['load1']} / {by[(r,'B')]['load1']} / {by[(r,'A2')]['load1']} |")

print("\n## latency percentiles (client-side, microseconds; median across rounds of each round's percentile)\n")
print("| shape | arm | n per round | p0 | p25 | p50 | p95 | p99 |")
print("|---|---|---|---|---|---|---|---|")
for sh, desc in SHAPES:
    for arm in arms:
        ls = [by[(r, arm)]["cells"][sh]["lat"] for r in rounds]
        f = lambda k: st.median(x[k] for x in ls)
        print(f"| {desc} | {arm} | {ls[0]['n']:,} | {f('p0_us'):.0f} | {f('p25_us'):.0f} | "
              f"{f('p50_us'):.0f} | {f('p95_us'):.0f} | {f('p99_us'):.0f} |")
