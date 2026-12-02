#!/usr/bin/env python3
"""microsumm.py <syncbench.jsonl> ...: syncbench's lines as tables, each cell with its unit.

H4's phases (a row a phase, in the order run), H5's rounds, and, for the
lines that carry a histogram, each phase's syncs by length in the regimes the
server's cells are read in (bucket k is [2^k, 2^(k+1)) us: "8.2 ms and over" is
bucket 13 up), with the bodies a phase built beside its syncer where it built any.
"""
import json, os, sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from gesumm import REGIMES as G  # noqa: E402

L = [json.loads(l) for f in sys.argv[1:] for l in open(f)]
us = lambda v: "%s µs" % format(int(v), ",")

P = [r for r in L if "syncs" in r]
if P:
    print("| write, gap | phase | syncs | a sync p50 | mean | p99 | syncs begun inside another | its end after the other's end, p50 | a write to the end of the first sync begun after it: p50 | mean | p99 |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for r in P:
        two = r["phase"] in ("two", "twofd")
        print("| %d B, %d µs | %s | %s syncs/s | %s | %s | %s | %s | %s | %s | %s | %s |" % (
            r["write_bytes"], r["gap_us"], r["phase"], format(int(round(r["syncs"] / r["seconds"])), ","), us(r["sync_p50"]),
            us(r["sync_mean"]), us(r["sync_p99"]), ("%.0f %%" % (100.0 * r["overlapped"] / max(r["syncs"], 1))) if two else "-",
            us(r["after_other_end_p50"]) if two else "-", us(r["durable_wait_p50"]),
            us(r["durable_wait_mean"]), us(r["durable_wait_p99"])))

H5 = [r for r in L if r["phase"] == "h5"]
if H5:
    print()
    print("| bytes | rounds | write + fdatasync p50 | mean | p99 | RWF_DSYNC write p50 | mean | p99 |")
    print("|---|---|---|---|---|---|---|---|")
    for r in H5:
        print("| %s B | %s rounds | %s | %s | %s | %s | %s | %s |" % (
            format(r["write_bytes"], ","), format(r["rounds"], ","), us(r["write_fdatasync_p50"]), us(r["write_fdatasync_mean"]),
            us(r["write_fdatasync_p99"]), us(r["rwf_dsync_p50"]), us(r["rwf_dsync_mean"]), us(r["rwf_dsync_p99"])))

H = [r for r in L if r["phase"].endswith("-hist")]
if H:
    print()
    print("| write, gap | phase | syncs | " + " | ".join(g[0] for g in G) + " | bodies built | a body's zeroing, mean | its fsync, mean | syncs of 131 ms and over | of them overlapping a body's build |")
    print("|---|---|---|" + "---|" * (len(G) + 5))
    for r in H:
        n, t = sum(r["hist"]), sum(r["hist_us"])
        cells = ["%d syncs, %.1f s (%.0f %% of the syncs' time)" % (sum(r["hist"][lo:hi + 1]), sum(r["hist_us"][lo:hi + 1]) / 1e6,
                                                                   100.0 * sum(r["hist_us"][lo:hi + 1]) / max(t, 1)) for _, lo, hi in G]
        body = ["%d bodies" % r["bodies"], us(r["body_zeroing_mean"]), us(r["body_fsync_mean"]),
                "%d syncs" % r["syncs_131ms_and_over"], "%d syncs" % r["of_them_overlapping_a_body"]] if "bodies" in r else ["-"] * 5
        print("| %d B, %d µs | %s | %s syncs | %s | %s |" % (r["write_bytes"], r["gap_us"], r["phase"][:-5], format(n, ","),
                                                         " | ".join(cells), " | ".join(body)))
