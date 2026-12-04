#!/usr/bin/env python3
"""h3_seconds.py <cell-dir>: every second of the cell's window whose log write averages over
10 µs (`cwf_flush_write_us` / `cwf_flush_write_n`, the second's delta), with the second's
writes, its mean and max write, whether the log rolled in it, and the pool's taken count then
(from `<cell-dir>.side.jsonl`, the sample nearest the second's end)."""
import gzip, json, os, sys


def opn(p):
    return open(p) if os.path.exists(p) else gzip.open(p + ".gz", "rt")

d = sys.argv[1]
w = json.load(open(d + "/window.json"))
t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
S = [s for s in map(json.loads, opn(d + "/gcsamples.jsonl")) if "err" not in s and t0 <= s["t"] <= t1]
Q = [(x["t"], x["pool"]) for x in map(json.loads, opn(d + ".side.jsonl")) if x.get("pool")]
mi = lambda s, k: int(s["meta"].get(k, 0) or 0)
for a, b in zip(S, S[1:]):
    n = mi(b, "cwf_flush_write_n") - mi(a, "cwf_flush_write_n")
    u = mi(b, "cwf_flush_write_us") - mi(a, "cwf_flush_write_us")
    if n and u / n > 10:
        taken = min(Q, key=lambda q: abs(q[0] - b["t"]))[1].get("wal_pool_taken") if Q else "-"
        print("%+5.1f s  writes %6d  mean %6.1f us  max-so-far %s us  rolls %d  taken %s" % (
            b["t"] - t0, n, u / n, mi(b, "cwf_flush_write_max_us"),
            mi(b, "wal_rolls") - mi(a, "wal_rolls"), taken))
