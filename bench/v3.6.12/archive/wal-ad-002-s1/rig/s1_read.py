#!/usr/bin/env python3
"""WAL-AD-002-S1: H4's inputs by arm (driver percentiles, rt90, aborts, failed) and the read-only-commit check of the
parked-commit gap. Usage: s1_read.py <rep dir>..."""
import json, sys
from pathlib import Path

for d in map(Path, sys.argv[1:]):
    drv = json.load(open(d / "driver.json"))
    tx = drv["tx"]
    writers = sum(tx[k]["commits"] for k in ("new_order", "payment", "delivery"))
    readers = sum(tx[k]["commits"] for k in ("order_status", "stock_level"))
    print(json.dumps({"rep": str(d), "nopm": round(drv["throughput"]["nopm"]), "tpm": drv["throughput"]["tpm"],
                      "aborts": drv["aborts"], "failed": drv["failed"], "intended_rollback": drv["intended_rollback"],
                      "writer_commits": writers, "reader_commits": readers,
                      "checks": json.load(open(d / "checks.json")) if (d / "checks.json").exists() else None}))
    for k, v in tx.items():
        print("  ", k, {x: v[x] for x in ("commits", "p50_ms", "p90_ms", "p95_ms", "p99_ms", "p999_ms", "max_ms", "mean_ms", "rt90_ok")})
