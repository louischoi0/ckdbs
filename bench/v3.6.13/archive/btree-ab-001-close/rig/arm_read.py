#!/usr/bin/env python3
"""WAL-AD-002: one line of H1/H2 figures per rep dir (the archive harness's rep<N>/). Every engine figure is the
window's delta (engine_end - engine_start); the device's from /proc/diskstats over the same window (os_start/os_end).
Usage: arm_read.py <rep dir>... ; prints JSON lines."""
import json, sys
from pathlib import Path

# Instance-wide fields only (sys-views.md §7, wal.md §3): the collector's start and end snapshots may read different
# cores, so a per-core field's delta (wal_image_bytes, wal_packed_image_bytes) is not a window figure and is left out.
# pool_*: one pool for the instance (eviction.md) [assumed instance-wide: page_store_.pool_counters()].
META = ["wal_append_lsn", "pool_fetch_image_bytes", "pool_fetch_images", "contention_checkpoint_pages_written", "wal_rolls"]


def meta(rows):
    return {f: v for _, f, v in rows}


def spans(rows):
    """{(core, span): (count, total_us, max_us)}; the NULL-core total rows keyed by core None."""
    return {(r[0], r[1]): (r[2], r[3], r[4]) for r in rows}


def num(x):
    try:
        return float(x)
    except (TypeError, ValueError):
        return None


for d in map(Path, sys.argv[1:]):
    c = json.load(open(d / "collect.json"))
    drv = json.load(open(d / "driver.json"))
    w = (c["window_ns"][1] - c["window_ns"][0]) / 1e9
    ma, mb = meta(c["engine_start"]["meta"]), meta(c["engine_end"]["meta"])
    sa, sb = spans(c["engine_start"]["commit_wait_spans"]), spans(c["engine_end"]["commit_wait_spans"])
    cores = sorted({k[0] for k in sb if k[0] is not None})
    delta = lambda name, i: sum(sb.get((k, name), (0, 0, 0))[i] - sa.get((k, name), (0, 0, 0))[i] for k in cores)
    commits = delta("commits", 0)
    wait_us = delta("w3_sync_wait", 1) + delta("w4_sync", 1)
    dev = {k: (sb.get((None, k), (0, 0, 0)), sa.get((None, k), (0, 0, 0))) for k in ("device_write", "device_sync")}
    dsync_n = dev["device_sync"][0][0] - dev["device_sync"][1][0]
    dsync_us = dev["device_sync"][0][1] - dev["device_sync"][1][1]
    da, db = c["os_start"]["disk"], c["os_end"]["disk"]
    dev_bytes = (db["write_sectors"] - da["write_sectors"]) * 512
    out = {"rep": str(d), "window_s": round(w, 1), "nopm": round(drv["throughput"]["nopm"]), "failed": drv["failed"],
           "parked_commits": commits, "device_write_bytes": dev_bytes,
           "device_bytes_per_commit": round(dev_bytes / commits) if commits else None,
           "commit_wait_us_per_commit": round(wait_us / commits, 1) if commits else None,
           "device_sync_n": dsync_n, "device_sync_mean_us": round(dsync_us / dsync_n, 1) if dsync_n else None,
           "device_util_pct": round(100 * (db["io_ms"] - da["io_ms"]) / 1000 / w, 1)}
    for k in META:
        a, b = num(ma.get(k)), num(mb.get(k))
        out[k] = (b - a) if a is not None and b is not None else ("absent" if k not in mb else mb.get(k))
    out["log_bytes_per_commit"] = round(out["wal_append_lsn"] / commits) if commits and isinstance(out["wal_append_lsn"], float) else None
    out["cores_read"] = [ma.get("core"), mb.get("core")]
    print(json.dumps(out))
