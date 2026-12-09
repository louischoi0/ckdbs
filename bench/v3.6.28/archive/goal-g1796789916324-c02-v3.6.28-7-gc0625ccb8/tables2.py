#!/usr/bin/env python3
"""Tables for the results file, one group of cells per call: tables2.py <kind> cell...  (kind: main | pct | waits | t1)"""
import json, sys
from pathlib import Path
R = Path.home() / "bench-runs/g1796789916324/runs"
kind, cells = sys.argv[1], sys.argv[2:]


def meta(c, w):
    return {(r[0], r[1]): r[2] for r in c[w]["meta"]}


def dm(m0, m1, k):
    for (a, b), v in m1.items():
        if b == k:
            try:
                return int(v) - int(m0.get((a, b), 0))
            except ValueError:
                return 0
    return 0


def waits(c):
    out = {}
    for w, sign in (("engine_start", -1), ("engine_end", 1)):
        for row in c[w]["wait_stats"]:
            ev = row[1]
            n, us = out.get(ev, (0, 0))
            out[ev] = (n + sign * row[3], us + sign * row[4])
    return out


def load(t):
    p = R / t
    s = json.load(open(p / "summary.json"))
    c = json.load(open(p / "collect.json"))
    return s, c


if kind == "main":
    print("| cell | TPS | score | NOPM | serialization aborts | server CPU µs/commit | log KB/commit | split bytes/commit | writer syncs/s | commit wait µs/commit | lock wait µs/commit | load at start |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for t in cells:
        s, c = load(t)
        m0, m1 = meta(c, "engine_start"), meta(c, "engine_end")
        sec = s.get("measure_s", 120)
        commits = s["tps"] * sec
        w = waits(c)
        print(f"| `{t}` | {s['tps']:,.0f} | {s['score']:,.0f} | {s['nopm']:,.0f} | {s['aborts'].get('serialization', 0)} | {s['cpu_us_tx']:.0f} | "
              f"{dm(m0, m1, 'wal_append_lsn') / commits / 1024:.2f} | {dm(m0, m1, 'wal_packed_split_bytes') / commits:.0f} | "
              f"{dm(m0, m1, 'contention_syncs_writer') / sec:,.0f} | {w.get('commit.wal_flush', (0, 0))[1] / commits:,.0f} | "
              f"{w.get('app.lock_wait', (0, 0))[1] / commits:,.0f} | {s['host']['loadavg'][0]:.1f} |")
elif kind == "pct":
    print("| cell | type | commits | mean | p50 | p90 | p95 | p99 | p99.9 | max |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    for t in cells:
        d = json.load(open(R / t / "driver.json"))
        for k, v in sorted(d["tx"].items()):
            print(f"| `{t}` | {k} | {v['commits']:,} | {v['mean_ms']:.2f} | {v['p50_ms']:.1f} | {v['p90_ms']:.1f} | {v['p95_ms']:.1f} | {v['p99_ms']:.1f} | "
                  f"{v['p999_ms']:.0f} | {v['max_ms']:.0f} |")
elif kind == "waits":
    print("| cell | samples | `commit.wal_flush` | `app.lock_wait` | `cpu.on_cpu` (RUNNABLE) | `sysio.wal_write` | `sysio.checkpoint` | `io.page_read` | other |")
    print("|---|---|---|---|---|---|---|---|---|")
    for t in cells:
        a = json.load(open(R / t / "ash.json"))
        tot = sum(v for _, v in a)
        by = {}
        for k, v in a:
            ev = k[0] if isinstance(k, list) else k.get("event")
            by[ev] = by.get(ev, 0) + v
        names = ["commit.wal_flush", "app.lock_wait", "cpu.on_cpu", "sysio.wal_write", "sysio.checkpoint", "io.page_read"]
        oth = tot - sum(by.get(n, 0) for n in names)
        print(f"| `{t}` | {tot:,} | " + " | ".join(f"{by.get(n, 0) / tot * 100:.1f} %" for n in names) + f" | {oth / tot * 100:.1f} % |")
