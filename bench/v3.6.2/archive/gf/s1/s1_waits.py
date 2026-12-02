#!/usr/bin/env python3
"""s1_waits.py <cell-dir>...: the `Waits (last run)` rows (bench/README.md), GC's gcwaits.py with
every cell carrying its unit: `sys.ash` at 10 Hz over the timed window grouped by state, event
and class (window.json, as FN's window.py wrote it), and eqbench's exact `sys.wait_stats` deltas
over the mix beside it."""
import collections, json, os, sys

print("| cell | window | ASH samples (late) | by class | top events | `commit.wal_flush` by core | exact, an operation: `commit.wal_flush` | `sched.run_queue` | `app.lock_wait` |")
print("|---|---|---|---|---|---|---|---|---|")
for d in sys.argv[1:]:
    tag = os.path.basename(d.rstrip("/"))
    w = json.load(open(d + "/window.json"))
    o = json.load(open(d + "/out.json"))
    mix = next(p for p in o["phases"] if p["name"] == "mix")
    ops = mix["latency"]["ops"]
    G = (w.get("ash") or {}).get("groups") or []
    n = sum(g[4] for g in G)
    late = sum(g[5] for g in G)
    cls, ev, core = collections.Counter(), collections.Counter(), collections.Counter()
    for c, _state, e, k, cnt, _late in G:
        cls[k] += cnt
        ev[e] += cnt
        if e == "commit.wal_flush":
            core[c] += cnt
    sh = lambda C, top: ", ".join(f"{k} {100 * v / n:.0f} %" for k, v in C.most_common(top)) if n else "-"  # noqa: E731
    exact = {e["name"]: e["total_us"] for e in mix["events"]}
    ex = " | ".join(f"{format(int(round(exact.get(e, 0) / ops)), ',')} µs" for e in ("commit.wal_flush", "sched.run_queue", "app.lock_wait"))
    bc = ", ".join(f"core {c}: {100 * v / n:.0f} %" for c, v in sorted(core.items())) if n else "-"
    print(f"| {tag} | {w.get('window_s', 0):.0f} s | {format(n, ',')} samples ({late} late) | {sh(cls, 5)} | {sh(ev, 5)} | {bc} | {ex} |")
