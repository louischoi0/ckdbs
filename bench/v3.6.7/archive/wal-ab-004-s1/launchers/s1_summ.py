#!/usr/bin/env python3
"""s1_summ.py <run-dir>: WAL-AB-004-S1's tables, one row a cell of cells.txt.

Over each cell's timed window (window.json: window_start_unix, window_s):
- table 1 (H1, H2): eqbench's rate and server CPU an operation; device MiB written (devsample.py,
  first and last sample inside the window, the whole nvme0n1: log and data file); device MiB read
  (s5side.py's /proc/diskstats sectors read, the same span) beside the pool's reads in the window
  times the segment size (what the preparer asked of the file, from the cache or the device);
- table 2 (H3): the roll's wait on the body ahead (sys.meta's wal_roll_body_*, read on core 0, a
  log-wide count): hit / waited / inline, the wait's sum, in the window;
- table 3 (H4): the wal directory's bytes, the highest second of the whole cell (startup to stop,
  not the window alone) and of its pooled bodies (files named *.body) alone, with their count.
Values a sample line does not carry print "-".
"""
import gzip, json, os, sys

run = sys.argv[1]
SEG = 64 << 20


def lines(p):
    if not os.path.exists(p):
        p += ".gz"
    if not os.path.exists(p):
        return []
    return [json.loads(l) for l in (gzip.open(p, "rt") if p.endswith(".gz") else open(p)) if l.strip()]


def span(S, f):
    if len(S) < 2:
        return None
    a, b = f(S[0]), f(S[-1])
    return None if a is None or b is None else b - a


rows = []
for line in open(os.path.join(run, "cells.txt")):
    tag, arm, cores, _, gated = line.split()
    d = os.path.join(run, tag)
    w = json.load(open(d + "/window.json"))
    o = json.load(open(d + "/out.json"))
    m = next(p for p in o["phases"] if p["name"] == "mix")
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    D = [s for s in lines(os.path.join(run, tag + ".dev.jsonl")) if t0 <= s["t"] <= t1]
    side = lines(os.path.join(run, tag + ".side.jsonl"))
    W = [s for s in side if t0 <= s["t"] <= t1]
    Wd = [s for s in W if s.get("disk")]
    Wp = [s for s in W if s.get("pool")]
    g = lambda s, k: None if k not in s["pool"] else int(s["pool"][k])
    r = {"tag": tag, "arm": "B'" if arm == "BP" else arm, "gated": gated.split("=")[1],
         "tps": m["throughput_ops"], "cpu": m["server_cpu_us_per_op"]}
    r["wmib"] = span(D, lambda s: s["w_sectors"] * 512 / 2**20)
    r["rmib"] = span(Wd, lambda s: s["disk"][1] * 512 / 2**20)
    for k in ("taken", "read", "built"):
        r[k] = span(Wp, lambda s: g(s, "wal_pool_" + k))
    for k in ("hit", "waited", "inline", "wait_us", "us"):
        r["b_" + k] = span(Wp, lambda s: g(s, "wal_roll_body_" + k))
    peak, bpeak, bn = 0, 0, 0
    for s in side:
        fl = s.get("files") or []
        peak = max(peak, sum(f[2] for f in fl))
        b = [f for f in fl if f[0].endswith(".body")]
        if sum(f[2] for f in b) > bpeak:
            bpeak, bn = sum(f[2] for f in b), len(b)
    r["peak"], r["bpeak"], r["bn"] = peak / 2**20, bpeak / 2**20, bn
    r["files"] = max((len(s.get("files") or []) for s in side), default=0)
    rows.append(r)

f = lambda v, fmt="%d": "-" if v is None else (fmt % v)
c = lambda v: "-" if v is None else format(round(v), ",")
print("| cell | arm | gated | rate (tps) | server CPU an op (µs) | device MiB written | device MiB read | pool read x 64 MiB | taken / read / built |")
print("|---|---|---|---|---|---|---|---|---|")
for r in rows:
    asked = None if r["read"] is None else r["read"] * SEG / 2**20
    print("| %s | %s | %s | %s | %s | %s | %s | %s | %s / %s / %s |" % (
        r["tag"], r["arm"], r["gated"], c(r["tps"]), c(r["cpu"]), c(r["wmib"]), f(r["rmib"], "%.1f"), c(asked),
        f(r["taken"]), f(r["read"]), f(r["built"])))
print()
print("| cell | arm | roll body: hit / waited / inline | wait on the body, sum (µs) | body work at the roll, sum (µs) |")
print("|---|---|---|---|---|")
for r in rows:
    print("| %s | %s | %s / %s / %s | %s | %s |" % (r["tag"], r["arm"], f(r["b_hit"]), f(r["b_waited"]), f(r["b_inline"]),
                                                c(r["b_wait_us"]), c(r["b_us"])))
print()
print("| cell | arm | wal directory, highest second (MiB) | most files at once | pooled bodies, highest second (MiB) | bodies then |")
print("|---|---|---|---|---|---|")
for r in rows:
    print("| %s | %s | %s | %d | %s | %d |" % (r["tag"], r["arm"], c(r["peak"]), r["files"], c(r["bpeak"]), r["bn"]))
