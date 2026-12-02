#!/usr/bin/env python3
"""rollsync.py <cell-dir> ...: a cell's window second by second - segment rolls, the log syncs of
262 ms and over that ended, and those of 16.4 to 262 ms - and how far into its segment the log was
when each sync of 262 ms and over was noted.

A sync is noted at its end, so a sync of half a second shows up to a second after the event that
made it. The next segment's body is asked for when the log passes half a segment
(src/wal/stream.cpp, "Past half a segment"): "since the roll" is the seconds from the last roll to
the sync's second over the seconds between that roll and the next (the last interval's length
where the window ends first).
"""
import gzip, json, os, sys


def samples(d):
    p = d + "/gcsamples.jsonl"
    return open(p) if os.path.exists(p) else gzip.open(p + ".gz", "rt")


print("| cell | rolls | syncs of 262 ms and over | each second, three counts: rolls / syncs of 262 ms and over / syncs of 16.4 to 262 ms | each long sync's place, as a fraction of its segment's seconds (0 the roll, 0.5 the body's ask, 1 the next roll) |")
print("|---|---|---|---|---|")
for d in sys.argv[1:]:
    w = json.load(open(d + "/window.json"))
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [json.loads(l) for l in samples(d)]
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    big = lambda s, lo, hi: sum(x[3] for x in s["hist"] if x[0] is None and x[1] == "device_sync" and lo <= x[2] <= hi)
    rolls = lambda s: int(s["meta"].get("wal_rolls", 0) or 0)
    sec = [(rolls(b) - rolls(a), big(b, 18, 31) - big(a, 18, 31), big(b, 14, 17) - big(a, 14, 17)) for a, b in zip(S, S[1:])]
    at = [i for i, x in enumerate(sec) for _ in range(x[0])]
    gaps = [b - a for a, b in zip(at, at[1:])]
    place = []
    for i, x in enumerate(sec):
        for _ in range(x[1]):
            before = [r for r in at if r <= i]
            if not before or not gaps:
                place.append("before the first roll")
                continue
            k = len(before) - 1
            place.append("%.2f" % ((i - before[-1]) / max(gaps[min(k, len(gaps) - 1)], 1)))
    print("| %s | %d rolls | %d syncs | %s | %s |" % (os.path.basename(d.rstrip("/")), sum(x[0] for x in sec), sum(x[1] for x in sec),
                                                " ".join("%d/%d/%d" % x for x in sec), ", ".join(place) or "-"))
