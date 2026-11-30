#!/usr/bin/env python3
"""The `grp` cell split by mode: a run under 15 us/stmt is the fast mode (sync in
the drain), the rest the slow mode. Usage: fa_close_modes.py fa-close-c1.json"""
import json, statistics as st, sys
recs = json.load(open(sys.argv[1]))
for arm in ("A", "B", "A2"):
    v = [(r["cells"]["grp"]["cpu_us_per_stmt"], r["cells"]["grp"]["stmts_per_s"]) for r in recs if r["arm"] == arm]
    fast = [x for x in v if x[0] < 15]; slow = [x for x in v if x[0] >= 15]
    f = lambda xs, i: (f"{st.median(x[i] for x in xs):,.1f} ({min(x[i] for x in xs):,.1f}..{max(x[i] for x in xs):,.1f})" if xs else "-")
    print(f"| {arm} | {len(fast)} | {f(fast,0)} | {f(fast,1)} | {len(slow)} | {f(slow,0)} | {f(slow,1)} |")
