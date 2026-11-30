#!/usr/bin/env python3
"""Per-round B/A matrices (CPU per statement; statements per second) for fa_close.py's JSON.
Usage: fa_close_matrix.py fa-close-c1.json"""
import json, sys
recs = json.load(open(sys.argv[1]))
S = ["sel", "rng4", "rng100", "rng2000", "rng50000", "walk", "ins", "upd", "del", "updlist", "walkupd", "grp"]
by = {(r["round"], r["arm"]): r["cells"] for r in recs}
rounds = sorted({r["round"] for r in recs})
for title, key, ctl in (("B/A server CPU per statement", "cpu_us_per_stmt", "B"),
                        ("A2/A server CPU per statement (same-binary control)", "cpu_us_per_stmt", "A2"),
                        ("B/A statements per second", "stmts_per_s", "B")):
    print(f"\n**{title}**, one row a round (no unit: a ratio)\n")
    print("| round | " + " | ".join(S) + " |")
    print("|---|" + "---|" * len(S))
    for r in rounds:
        print(f"| {r} | " + " | ".join(f"{by[(r, ctl)][s][key] / by[(r, 'A')][s][key]:.3f}" for s in S) + " |")
