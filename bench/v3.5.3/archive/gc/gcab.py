#!/usr/bin/env python3
"""gcab.py <cell-dir>...: an A/B's cells from each out.json - rate, latency, server CPU and
eqbench's exact `sys.wait_stats` deltas over the mix, µs an operation, each cell with its unit. Works for a binary
without `sys.commit_wait_spans` (the base arm), which gcsumm.py does not."""
import json
import os
import sys

EV = ("commit.wal_flush", "sched.run_queue", "app.lock_wait")
print("| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | "
      + " | ".join(e + " an operation" for e in EV) + " |")
print("|---|" + "---|" * (9 + len(EV)))
for d in sys.argv[1:]:
    o = json.load(open(d + "/out.json"))
    m = next(p for p in o["phases"] if p["name"] == "mix")
    L, ops = m["latency"], m["latency"]["ops"]
    ms = lambda k: f"{L[k] / 1000:,.2f} ms"  # noqa: E731
    ex = {e["name"]: e["total_us"] for e in m["events"]}
    # Every cell carries its unit (bench/README.md).
    print(f"| {os.path.basename(d.rstrip('/'))} | {m['throughput_ops']:,.0f} tps | {ms('p0_us')} | {ms('p25_us')} | {ms('p50_us')} | "
          f"{ms('p95_us')} | {ms('p99_us')} | {ms('max_us')} | {m['server_cpu_us_per_op']:,.0f} µs | "
          f"{o['meta']['mix']['transactions_failed']} failed | " + " | ".join(f"{ex.get(e, 0) / ops:,.0f} µs" for e in EV) + " |")
