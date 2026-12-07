#!/usr/bin/env python3
"""s3summ.py <cell-dir>...: WAL-AF-002-S3's H1 and H4 rows a cell, from the server's checkpoint
lines (log_level info; serverlog.checkpoint, the last 400) and afsumm's window.

H1: the publish's pages = checkpoint pages written in the window (meta) less the pages the runs
ended in the window wrote in their steps; share = that over pages written. Also the runs' own
`publish_left` over the log (every run logged, warm-up included).
H4: for each anchor, its redo start against its begin record (checkpoint_lsn) and against the
previous anchor's begin record: `behind` = the anchor's redo start lies below the previous
anchor's checkpoint_lsn (a page held the redo start across a run).
"""
import json, os, re, sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_argv, sys.argv = sys.argv, sys.argv[:1]
import afsumm  # noqa: E402  (its module body tabulates argv; given none here)
sys.argv = _argv


def kv(line):
    return {k: v for k, v in re.findall(r"(\w+)=(\S+)", line)}


def cell(d):
    S, D, mix = afsumm.load(d)
    written = afsumm.meta(S, "contention_checkpoint_pages_written")
    cols, R = afsumm.runs(S)
    steps = sum(r["pages_flushed"] for r in R)
    o = []
    pub = written - steps
    o.append(("H1 publish pages (written less steps), share", "%d, %.1f %%" % (pub, 100.0 * pub / max(written, 1))))
    lines = open(d + "/serverlog.checkpoint").read().splitlines()
    runs = [kv(l) for l in lines if "publish_left=" in l]
    left = sum(int(r["publish_left"]) for r in runs)
    o.append(("runs logged, publish_left summed", "%d, %d" % (len(runs), left)))
    anchors = [kv(l) for l in lines if "anchor published" in l]
    # the mount's synchronous anchors (redo start = begin, at the log's head) are not cadence runs
    anchors = [a for a in anchors if "checkpoint_lsn" in a and int(a["checkpoint_lsn"]) > 1000000
               and a["redo_start"] != a["checkpoint_lsn"]]  # nor the stop's (redo start = begin)
    gaps, behind, per = [], 0, []
    for i, a in enumerate(anchors):
        c, r = int(a["checkpoint_lsn"]), int(a["redo_start"])
        gaps.append(c - r)
        if i > 0:
            pc = int(anchors[i - 1]["checkpoint_lsn"])
            per.append(c - pc)
            if r < pc:
                behind += 1
    if gaps:
        g = sorted(gaps)
        o.append(("H4 anchors, begin less redo start: median, max MB", "%d, %.1f, %.1f" % (len(g), g[len(g) // 2] / 1e6, g[-1] / 1e6)))
        if per:
            p = sorted(per)
            o.append(("H4 log a period: median MB; median gap in periods", "%.1f; %.2f" % (p[len(p) // 2] / 1e6, g[len(g) // 2] / max(p[len(p) // 2], 1))))
        o.append(("H4 anchors whose redo start is below the previous begin", "%d of %d" % (behind, max(len(anchors) - 1, 0))))
    return o


if __name__ == "__main__":
    cells = [cell(d.rstrip("/")) for d in sys.argv[1:]]
    names = [os.path.basename(d.rstrip("/")) for d in sys.argv[1:]]
    keys = []
    for c in cells:
        for k, _ in c:
            if k not in keys:
                keys.append(k)
    print("| | " + " | ".join(names) + " |")
    print("|---|" + "---|" * len(names))
    for k in keys:
        print("| " + k + " | " + " | ".join(dict(c).get(k, "-") for c in cells) + " |")
