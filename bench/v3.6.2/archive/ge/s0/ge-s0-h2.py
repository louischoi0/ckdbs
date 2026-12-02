#!/usr/bin/env python3
"""ge-s0-h2.py <gc cell dir> ...: what GC-S2's archive says of H2.

The archive has no data-file sync on the log sync's timeline. What it has, a
second: the device_sync histogram and sys.meta's counters. This prints the
meta keys that move with a checkpoint or a data-file sync, and, a second,
the long log syncs (8.2 ms and over) beside each such key's delta.
"""
import gzip, json, os, sys


def samples(d):
    p = d + "/gcsamples.jsonl"
    return open(p) if os.path.exists(p) else gzip.open(p + ".gz", "rt")


for d in sys.argv[1:]:
    w = json.load(open(d + "/window.json"))
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [json.loads(l) for l in samples(d)]
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    keys = [k for k in S[0]["meta"] if any(x in k for x in ("checkpoint", "data_sync", "writeback", "ckpt"))]
    print("##", os.path.basename(d.rstrip("/")), "meta keys:", keys)
    hist = lambda s: {(r[0], r[1], r[2]): r[3] for r in s["hist"]}
    rows = []
    for a, b in zip(S, S[1:]):
        ha, hb = hist(a), hist(b)
        longs = sum(c - ha.get(k, 0) for k, c in hb.items() if k[0] is None and k[1] == "device_sync" and k[2] >= 13)
        alls = sum(c - ha.get(k, 0) for k, c in hb.items() if k[0] is None and k[1] == "device_sync")
        dm = {k: int(b["meta"][k]) - int(a["meta"][k]) for k in keys
              if str(a["meta"][k]).lstrip("-").isdigit() and str(b["meta"][k]).lstrip("-").isdigit()}
        rows.append((alls, longs, dm))
    moving = [k for k in keys if any(r[2].get(k, 0) for r in rows)]
    print("moving:", moving)
    for alls, longs, dm in rows:
        print(alls, longs, {k: dm[k] for k in moving})
