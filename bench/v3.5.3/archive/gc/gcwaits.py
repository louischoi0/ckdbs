#!/usr/bin/env python3
"""gcwaits.py <cell-dir>...

The `Waits (last run)` rows of a GC results file (bench/README.md, "The last
run of a repeated cell collects its waits"), from each cell's window.json as
FN's window.py wrote it: `sys.ash` at 10 Hz over the timed window grouped by
core, state, event and class, and eqbench's exact `sys.wait_stats` deltas over the mix beside it.
A GC cell is run once a binary and is its own last run.
"""
import collections
import json
import os
import sys

print("| cell | window s | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, us an operation: commit.wal_flush, sched.run_queue, app.lock_wait |")
print("|---|---|---|---|---|---|---|")
for d in sys.argv[1:]:
    tag = os.path.basename(d.rstrip("/"))
    w = json.load(open(d + "/window.json"))
    o = json.load(open(d + "/out.json"))
    mix = next(p for p in o["phases"] if p["name"] == "mix")
    ops = mix["latency"]["ops"]
    a = w.get("ash") or {}
    G = a.get("groups") or []
    n = sum(g[4] for g in G)
    late = sum(g[5] for g in G)
    cls, ev, core = collections.Counter(), collections.Counter(), collections.Counter()
    for c, _state, e, k, cnt, _late in G:
        cls[k] += cnt
        ev[e] += cnt
        if e == "commit.wal_flush":
            core[c] += cnt
    sh = lambda C, top: ", ".join(f"{k} {100 * v / n:.0f} %" for k, v in C.most_common(top)) if n else "-"  # noqa: E731
    # The harness's own read of `sys.wait_stats` over the whole mix, a figure
    # an operation of that mix (the window's delta is over 28 of its 30 s).
    exact = {e["name"]: e["total_us"] for e in mix["events"]}
    ex = ", ".join(f"{exact.get(e, 0) / ops:.0f}" for e in ("commit.wal_flush", "sched.run_queue", "app.lock_wait"))
    bc = ", ".join(f"{c}: {100 * v / n:.0f} %" for c, v in sorted(core.items())) if n else "-"
    print(f"| {tag} | {w.get('window_s', 0):.0f} | {n} ({late}) | {sh(cls, 5)} | {sh(ev, 5)} | {bc} | {ex} |")
