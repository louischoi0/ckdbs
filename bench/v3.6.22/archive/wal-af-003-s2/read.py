#!/usr/bin/env python3
"""WAL-AF-003-S2: the readings of H1 to H4 for each arm's rep.

Usage: read.py <rep dir> [<rep dir> ...]   (each holds driver.json, host_load.json, collect.json[.gz], engine.log)
Reuses S0's derive.py for the section 1.2 rows; adds, as window differences of instance rows (core NULL):
log syncs of 8 ms and over (sys.commit_wait_span_histogram 'device_sync' buckets with a lower bound >= 8,192 us),
data syncs of 16 ms and over ('data_sync' buckets >= 16,384 us), the wait breakdown (sys.wait_stats), and the
driver's NOPM and per-type p50/p99, the probe, and the publish's parked data sync a run
(the run lines' data_park_us, the window's runs less the first: median and range).
"""
import json, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "wal-af-003-s0"))
import derive  # noqa: E402


def buckets(c, name, lo_min):
    return sum(n for lo, n, _ in derive.hist(c, name) if lo >= lo_min)


def waits(c):
    s = {r[1]: r for r in c["engine_start"]["wait_stats"] if r[0] is None}
    out = {}
    for r in c["engine_end"]["wait_stats"]:
        if r[0] is None and r[1] != "idle.background":
            us = (r[4] or 0) - (s.get(r[1], [0] * 6)[4] or 0)
            if us > 0:
                out[r[1]] = round(us / 1e6, 1)
    return dict(sorted(out.items(), key=lambda kv: -kv[1]))


for rep in sys.argv[1:]:
    c = derive.load(rep)
    d = derive.derive(rep)
    drv = json.load(open(os.path.join(rep, "driver.json")))
    hl = json.load(open(os.path.join(rep, "host_load.json")))
    d["log_syncs_8ms_plus"] = buckets(c, "device_sync", 8192)
    d["data_syncs_16ms_plus"] = buckets(c, "data_sync", 16384)
    d["nopm"] = drv["throughput"]["nopm"]
    d["p50_p99_ms"] = {t: (v["p50_ms"], v["p99_ms"]) for t, v in sorted(drv["tx"].items())}
    d["probe_syncs_6s"] = (hl.get("device_probe") or {}).get("syncs")
    d["guard_clean"] = (hl.get("guard") or {}).get("clean")
    w0, w1 = (t / 1e9 for t in c["window_ns"])
    park = sorted(r.get("data_park_us", 0) for r in derive.run_lines(rep, w0, w1)[1:])
    d["publish_data_park_us_median"] = park[len(park) // 2] if park else None  # the publish's parked data sync, a run
    d["publish_data_park_us_range"] = (park[0], park[-1]) if park else None
    d["waits_s"] = waits(c)
    d.pop("data_sync_hist", None)
    print(json.dumps(d))
