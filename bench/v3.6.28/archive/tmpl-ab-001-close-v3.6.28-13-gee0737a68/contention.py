#!/usr/bin/env python3
"""sys.meta's contention counters over each cell's collect window, a transaction (delta / the driver's commits).
Read-only over runs/*/collect.json and driver.json; prints the counters that move, and the OS's CPU split."""
import json, sys
from pathlib import Path
R = Path(__file__).resolve().parent / "runs"
TAGS = sys.argv[1:] or ["C02m-A-r2", "C02m-B-r2", "C02m-A-r3", "C02m-B-r3", "C04m-A-r3", "C04m-B-r3", "C02x-A-r3", "C02x-B-r3",
                        "E1-C02m-A-r1", "E1-C02m-B-r1", "E1-C02m-C-r1", "E1-C02m-A-r2", "E1-C02m-B-r2", "E1-C02m-C-r2",
                        "E2-C02m-A-r1", "E2-C02m-B-r1", "E2-C02m-C-r1", "E2-C02m-A-r2", "E2-C02m-B-r2", "E2-C02m-C-r2",
                        "E3-C02m-A-r1", "E3-C02m-B-r1", "E3-C02m-C-r1"]
KEYS = ["frame_table_waits", "frame_table_wait_us", "frame_table_parks", "page_latch_waits", "page_latch_spin_turns",
        "lock_partition_waits", "lock_partition_wait_us", "window_waits", "window_wait_us", "wal_stream_waits", "wal_stream_wait_us", "fence_walks"]
def meta(m):
    return {r[1]: r[2] for r in (m or []) if len(r) >= 3}
print("| cell | commits | " + " | ".join(k + " a transaction" for k in KEYS) + " | user CPU a transaction | system CPU a transaction | anon memory at window start | word moves in window (root, schema, resolve) |")
print("|---|---|" + "---|" * (len(KEYS) + 4))
for tag in TAGS:
    if not (R / tag / "collect.json").exists():
        continue
    c = json.load(open(R / tag / "collect.json")); d = json.load(open(R / tag / "driver.json"))
    n = sum(v["commits"] for v in d["tx"].values())
    s, e = meta(c["engine_start"].get("meta")), meta(c["engine_end"]["meta"])
    v = lambda k: (float(e.get("contention_" + k, 0)) - float(s.get("contention_" + k, 0))) / n
    w = lambda k: f"{s.get('contention_word_moves_' + k)}->{e.get('contention_word_moves_' + k)}"
    o0, o1 = c["os_start"], c["os_end"]
    unit = lambda k: " us" if k.endswith("_us") else ""
    print(f"| {tag} | {n} commits | " + " | ".join(f"{v(k):.3f}{unit(k)}" for k in KEYS) +
          f" | {(o1['cpu']['user_usec'] - o0['cpu']['user_usec']) / n:.0f} us | {(o1['cpu']['system_usec'] - o0['cpu']['system_usec']) / n:.0f} us"
          f" | {o0['memory']['anon'] / 2**20:.0f} MiB | {w('root')}, {w('schema')}, {w('resolve')} |")
