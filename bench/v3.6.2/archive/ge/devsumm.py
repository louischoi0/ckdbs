#!/usr/bin/env python3
"""devsumm.py <span> ...: the block device's own counters (devsample.py) over spans, each cell with its unit.

A span is one of
  whole:<label>:<dev.jsonl>             the whole file
  phases:<syncbench.jsonl>:<dev.jsonl>  a row for each syncbench phase, between its "t0" and "t1"
  cell:<cell-dir>:<dev.jsonl>           a cell's timed window (its window.json)
Deltas between the first and the last sample inside the bounds. A flush is one
cache flush the block layer issued to the device; its time is summed over
flushes, so with two in flight "the device flushing" can pass 100 %.
"""
import json, os, sys


def row(label, path, t0=None, t1=None):
    S = [json.loads(l) for l in open(path)]
    if t0 is not None:
        S = [s for s in S if t0 <= s["t"] <= t1]
    if len(S) < 2:
        print("| %s | under two samples | | | | | | | |" % label)
        return
    a, b = S[0], S[-1]
    dt = b["t"] - a["t"]
    d = lambda k: b[k] - a[k]
    print("| %s | %.0f s | %s writes/s | %.2f MiB/s | %s | %s flushes/s | %s | %.1f %% of the time | %.1f %% of the time |" % (
        label, dt, format(int(round(d("w_ios") / dt)), ","), d("w_sectors") * 512 / 1048576.0 / dt,
        ("%s µs" % format(int(round(1000.0 * d("w_ms") / d("w_ios"))), ",")) if d("w_ios") else "-",
        format(int(round(d("f_ios") / dt)), ","),
        ("%s µs" % format(int(round(1000.0 * d("f_ms") / d("f_ios"))), ",")) if d("f_ios") else "-",
        100.0 * d("f_ms") / (dt * 1000), 100.0 * d("io_ms") / (dt * 1000)))


print("| span | seconds | device writes | the device's bytes written | a device write, mean | cache flushes | a flush, mean | the device flushing | the device with I/O in flight |")
print("|---|---|---|---|---|---|---|---|---|")
for arg in sys.argv[1:]:
    kind, x, path = arg.split(":", 2)
    if kind == "whole":
        row(x, path)
    elif kind == "cell":
        w = json.load(open(x + "/window.json"))
        row(os.path.basename(x.rstrip("/")) + ", its window", path, w["window_start_unix"], w["window_start_unix"] + w["window_s"])
    else:
        seen, run = {}, os.path.basename(x)[:-len(".jsonl")]
        for l in open(x):
            r = json.loads(l)
            if r["phase"].endswith("-hist"):
                n = r["phase"][:-5]
                seen[n] = seen.get(n, 0) + 1
                row("syncbench `%s`%s, pass `%s`" % (n, " (again)" if seen[n] > 1 else "", run), path, r["t0"], r["t1"])
