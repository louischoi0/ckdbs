#!/usr/bin/env python3
"""s3_summ.py <run-dir>: WAL-AB-002-S3's H4/H5/H7 table, one row a cell of cells.txt.

Over each cell's timed window (window.json: window_start_unix, window_s):
- bytes written to nvme0n1 (devsample.py; first and last sample inside the window) - the whole
  device, the data file's writes included - and the same over an estimate of the window's
  transactions, eqbench's mix rate times the sampled seconds (the rate is eqbench's own mean over
  its mix, not a count over these seconds): H4;
- server CPU an operation (eqbench's `server_cpu_us_per_op`): H5;
- the pool's counts in the window (s5side.py, `<tag>.side.jsonl[.gz]`): the last sample at or
  before the window's end less the first at or after its start; and the time into the window at
  which the first body pooled (wal_pool_pooled > 0), from the window start: H7.
"""
import gzip, json, os, sys

run = sys.argv[1]


def lines(p):
    if not os.path.exists(p):
        p += ".gz"
    return [json.loads(l) for l in (gzip.open(p, "rt") if p.endswith(".gz") else open(p)) if l.strip()]


print("| cell | arm | cores | gated | rate (tps) | sampled s | transactions (estimate) | server CPU an op (µs) | device MiB written | device KiB a transaction (estimate) | pool in the window: taken / read / built | first body pooled (wal_pool_pooled > 0), from the window start |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|")
for line in open(os.path.join(run, "cells.txt")):
    tag, arm, cores, _, gated = line.split()
    d = os.path.join(run, tag)
    w = json.load(open(d + "/window.json"))
    o = json.load(open(d + "/out.json"))
    m = next(p for p in o["phases"] if p["name"] == "mix")
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [s for s in lines(os.path.join(run, tag + ".dev.jsonl")) if t0 <= s["t"] <= t1]
    if len(S) < 2:
        print("| %s | %s | %s | %s | under two device samples in the window |" % (tag, arm, cores, gated))
        continue
    mib = (S[-1]["w_sectors"] - S[0]["w_sectors"]) * 512 / 2**20
    secs = S[-1]["t"] - S[0]["t"]
    txn = m["throughput_ops"] * secs
    P = [(l["t"], l["pool"]) for l in lines(os.path.join(run, tag + ".side"  ".jsonl")) if l.get("pool")]
    inw = [p for p in P if t0 <= p[0] <= t1]
    g = lambda p, k: int(p.get("wal_pool_" + k, 0))
    pool = " / ".join(str(g(inw[-1][1], k) - g(inw[0][1], k)) for k in ("taken", "read", "built")) if len(inw) >= 2 else "-"
    held = next((t for t, p in P if g(p, "pooled") > 0), None)
    held = "never" if held is None else "%+.1f s" % (held - t0)
    print("| %s | %s | %s | %s | %s | %.1f | %d | %s | %.0f | %.2f | %s | %s |" % (
        tag, arm, cores, gated.split("=")[1], format(round(m["throughput_ops"]), ","), secs, txn,
        format(round(m["server_cpu_us_per_op"]), ","), mib, mib * 1024 / txn, pool, held))
