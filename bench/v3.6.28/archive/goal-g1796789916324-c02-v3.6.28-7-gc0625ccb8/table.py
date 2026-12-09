#!/usr/bin/env python3
"""Tables for the results file from runs/<cell>/{summary,collect,ash,host}.json."""
import json, sys, statistics as st
from pathlib import Path
R = Path.home() / "bench-runs/g1796789916324/runs"
cells = sys.argv[1:]
def meta(c, w): return {(r[0], r[1]): r[2] for r in c[w]["meta"]}
def d(m0, m1, k):
    try: return int(m1[("volume", k)]) - int(m0.get(("volume", k), 0))
    except Exception:
        for (a, b), v in m1.items():
            if b == k:
                return int(v) - int(m0.get((a, b), 0))
        return 0
print("| cell | TPS | score | NOPM | aborts (ser) | CPU µs/tx | log KB/commit | split B/commit (1 core) | commit wait ms (w3+w4) | syncs/s | load |")
print("|---|---|---|---|---|---|---|---|---|---|---|")
rows = {}
for t in cells:
    p = R / t
    if not (p / "summary.json").exists():
        print(f"| {t} | failed |"); continue
    s = json.load(open(p / "summary.json")); c = json.load(open(p / "collect.json"))
    m0, m1 = meta(c, "engine_start"), meta(c, "engine_end")
    commits = s["tps"] * 120
    lsn = d(m0, m1, "wal_append_lsn")
    spl = d(m0, m1, "wal_packed_split_bytes"); rowrec = d(m0, m1, "wal_packed_row_records")
    w3n = d(m0, m1, "cwf_w3_sync_wait_n"); w3 = d(m0, m1, "cwf_w3_sync_wait_us"); w4 = d(m0, m1, "cwf_w4_sync_us")
    syn = d(m0, m1, "contention_syncs_writer")
    cw = (w3 + w4) / max(1, w3n) / 1000
    rows[t] = s
    print(f"| {t} | {s['tps']:,.0f} | {s['score']:,.0f} | {s['nopm']:,.0f} | {s['aborts'].get('serialization',0)} | {s['cpu_us_tx']:.0f} | {lsn/commits/1024:.2f} | "
          f"{spl/max(1,w3n):.0f} | {cw:.2f} | {syn/120:.0f} | {s['host']['loadavg'][0]:.1f} |")
print()
print("| cell | type | commits | p50 | p90 | p99 | max |")
print("|---|---|---|---|---|---|---|")
for t, s in rows.items():
    for k, v in sorted(s["tx"].items()):
        print(f"| {t} | {k} | {v['commits']} | {v['p50_ms']:.1f} | {v['p90_ms']:.1f} | {v['p99_ms']:.1f} | {v.get('max_ms', float('nan')):.0f} |")
