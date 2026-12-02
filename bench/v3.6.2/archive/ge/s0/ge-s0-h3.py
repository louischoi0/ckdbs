#!/usr/bin/env python3
"""ge-s0-h3.py <gc cell dir> ...: H3's arithmetic over GC-S2's archived cells.

For each cell, over the samples inside its window (first against last, as
gcsumm.py): the device_sync histogram's E[S^2] / (2 E[S]) - the mean rest of
the sync a record lands in, if records arrive at random through time - beside
the measured mean w3_sync_wait a commit. E[S] is exact (the view's total over
its count); E[S^2] is an estimate from log2-microsecond buckets, bucket b
covering [2^b, 2^(b+1)) us, given three ways: every sync at its bucket's lower
edge, spread evenly inside its bucket, and at its upper edge.
"""
import gzip, json, os, sys


def samples(d):
    p = d + "/gcsamples.jsonl"
    return open(p) if os.path.exists(p) else gzip.open(p + ".gz", "rt")


def main():
    print("| cell | device syncs | E[S] us | rest low | rest even | rest high | w3 measured us | w3 / even | "
          "share of sync time in syncs >= 8.2 ms | commits waiting 2 syncs | time a sync in flight |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for d in sys.argv[1:]:
        w = json.load(open(d + "/window.json"))
        t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
        S = [json.loads(l) for l in samples(d)]
        S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
        a, b = S[0], S[-1]
        span = lambda s: {(r[0], r[1]): r[2:] for r in s["spans"]}
        hist = lambda s: {(r[0], r[1], r[2]): r[3] for r in s["hist"]}
        sa, sb, ha, hb = span(a), span(b), hist(a), hist(b)
        n = sb[(None, "device_sync")][0] - sa[(None, "device_sync")][0]
        tot = sb[(None, "device_sync")][1] - sa[(None, "device_sync")][1]
        buckets = {}
        for (core, name, bk), c in hb.items():
            if core is None and name == "device_sync":
                buckets[bk] = c - ha.get((core, name, bk), 0)
        lo = sum(c * (2.0 ** k if k else 0.0) ** 2 for k, c in buckets.items())
        hi = sum(c * (2.0 ** (k + 1)) ** 2 for k, c in buckets.items())
        ev = sum(c * ((x * x + x * y + y * y) / 3.0) for k, c in buckets.items()
                 for x, y in [((2.0 ** k if k else 0.0), 2.0 ** (k + 1))])
        long_t = sum(c * 1.5 * 2.0 ** k for k, c in buckets.items() if k >= 13)
        all_t = sum(c * 1.5 * 2.0 ** k for k, c in buckets.items())
        commits = w3 = two = 0
        for (core, name), v in sb.items():
            if core is None:
                continue
            dv = v[0] - sa[(core, name)][0]
            if name == "commits":
                commits += dv
            if name == "w3_sync_wait":
                w3 += v[1] - sa[(core, name)][1]
            if name == "syncs_waited_2":
                two += dv
        m = w3 / commits
        dt = (b["t"] - a["t"]) * 1e6
        print("| %s | %d | %.0f | %.0f | %.0f | %.0f | %.0f | %.2f | %.0f %% | %.0f %% | %.0f %% |" % (
            os.path.basename(d.rstrip("/")), n, tot / n, lo / (2 * tot), ev / (2 * tot), hi / (2 * tot), m,
            m / (ev / (2 * tot)), 100 * long_t / all_t, 100.0 * two / commits, 100.0 * tot / dt))


main()
