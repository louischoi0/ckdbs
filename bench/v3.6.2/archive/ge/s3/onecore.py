#!/usr/bin/env python3
"""onecore.py <cell-dir> ...: what the log's syncs and the sessions did in a one-core cell, a column
a cell, each cell with its unit: `sys.meta`'s counters as deltas over the cell's window, beside
gesumm.py's own figures for the same window."""
import os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import json  # noqa: E402
from gesumm import load, samples, us  # noqa: E402


def meta(d, key):
    w = json.load(open(d + "/window.json"))
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [json.loads(l) for l in samples(d)]
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    f = lambda s: int(float(s["meta"].get(key, 0) or 0))
    return f(S[-1]) - f(S[0])


def main():
    D = sys.argv[1:]
    C = [load(d) for d in D]
    n = lambda v, unit: "%s %s" % (format(int(round(v)), ","), unit)
    rows = [
        ("rate", [n(c["tps"], "tps") for c in C]),
        ("`w3_sync_wait` + `w4_sync` a commit", [us(c["w3"] + c["w4"]) for c in C]),
        ("log syncs (`wal_syncs`)", [n(meta(d, "wal_syncs"), "syncs") for d in D]),
        ("of them inline on the reactor (`contention_syncs_inline`)", [n(meta(d, "contention_syncs_inline"), "syncs") for d in D]),
        ("of them the writer thread's (`contention_syncs_writer`)", [n(meta(d, "contention_syncs_writer"), "syncs") for d in D]),
        ("group batches (`wal_group_batches`)", [n(meta(d, "wal_group_batches"), "batches") for d in D]),
        ("commits through three or more syncs", ["%.0f %%" % (100.0 * sum(c["waited"][2:]) / max(sum(c["waited"]), 1)) for c in C]),
        ("the writer's wait for the CPU a log sync", [us(c["writer"]["delay_ns"] / 1e3 / max(c["device_sync"][0], 1)) if c["writer"] else "-" for c in C]),
        ("`sched.run_queue` an operation", [us(c["events"].get("sched.run_queue", 0)) for c in C]),
        ("`app.lock_wait` an operation", [us(c["events"].get("app.lock_wait", 0)) for c in C]),
        ("the server's CPU an operation", [us(c["cpu"]) for c in C]),
        ("p50", ["%.2f ms" % (c["lat"]["p50_us"] / 1e3) for c in C]),
        ("p99", ["%.2f ms" % (c["lat"]["p99_us"] / 1e3) for c in C]),
        ("max", ["%.0f ms" % (c["lat"]["max_us"] / 1e3) for c in C]),
    ]
    print("| over the window | " + " | ".join(c["tag"] for c in C) + " |")
    print("|---|" + "---|" * len(C))
    for name, v in rows:
        print("| %s | %s |" % (name, " | ".join(v)))


if __name__ == "__main__":
    main()
