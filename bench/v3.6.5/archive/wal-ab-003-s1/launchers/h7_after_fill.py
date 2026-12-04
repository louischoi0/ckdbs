#!/usr/bin/env python3
"""h7_after_fill.py <run-dir> <tag>...: WAL-AB-002's H7 read only over the part of a B' cell's
window after the pool first held a body (`wal_pool_pooled` > 0): the pool's counts from the
first side sample at or after max(window start, first pooled) to the last at or before the
window's end (s5side.py's `<tag>.side.jsonl`)."""
import gzip, json, os, sys


def opn(p):
    return open(p) if os.path.exists(p) else gzip.open(p + ".gz", "rt")

run = sys.argv[1]
g = lambda p, k: int(p.get("wal_pool_" + k, 0))
for tag in sys.argv[2:]:
    w = json.load(open("%s/%s/window.json" % (run, tag)))
    t0 = w["window_start_unix"]; t1 = t0 + w["window_s"]
    Q = [(d["t"], d["pool"]) for d in map(json.loads, opn("%s/%s.side.jsonl" % (run, tag))) if d.get("pool")]
    first = next((q for q in Q if g(q[1], "pooled") > 0), None)
    if first is None:
        print("| %s | the pool never held a body |" % tag)
        continue
    inw = [q for q in Q if max(t0, first[0]) <= q[0] <= t1]
    if len(inw) < 2:
        print("| %s | under two samples after the fill |" % tag)
        continue
    a, b = inw[0][1], inw[-1][1]
    d = {k: g(b, k) - g(a, k) for k in ("pooled", "taken", "built", "refused", "overflow")}
    share = d["built"] / max(d["built"] + d["taken"], 1) * 100
    print("| %s | %+.1f s to %+.1f s | %d | %d | %d | %d / %d | %.0f %% |" % (
        tag, inw[0][0] - t0, inw[-1][0] - t0, d["pooled"], d["taken"], d["built"],
        d["refused"], d["overflow"], share))
