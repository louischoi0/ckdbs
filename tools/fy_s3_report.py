#!/usr/bin/env python3
"""FY-S3's close tables over several interleaved passes of `fy_s0.py --bin-off`
(`instructions/v3.2.0/workorder-fy-packed-split.md` §5): per cell, durability
and arm, the median over the passes and the pass range of FY-R7's figures
(throughput - rows, or scenario 5's commits, in the fixed time, or the index
build's seconds - and the
client p99) and FY-R9's three (the whole log a row, the commit wait, the
split's own bytes a record); then each pass's `pack` / `off` ratio, whose
range is the cell's run-to-run spread; then the last pass's ASH waits.

    fy_s3_report.py RUNS-p1.jsonl RUNS-p2.jsonl ...
"""
import gzip
import json
import statistics
import sys
from collections import defaultdict

from fy_s0_report import hist_q, rows_of  # scenario 5's rows are its commits


def figures(r):
    d = r.get("d") or {}
    m = d.get("meta", {})
    rows = rows_of(r) or 0
    log = m.get("wal_append_lsn", 0)
    sr = m.get("wal_split_records", 0) + m.get("wal_packed_split_records", 0)
    sb = m.get("wal_split_bytes", 0) + m.get("wal_packed_split_bytes", 0)
    w = d.get("waits", {}).get("commit.wal_flush", {"count": 0, "total_us": 0})
    client = r.get("client_ms") or {}
    return {
        # IB is one statement: its throughput is the build's time (lower is better).
        "thru": r.get("build_s") if r["cell"] == "IB" else rows,
        "p99_ms": client.get("p99"),
        "log_row": log / rows if rows else None,
        "flush_us": w["total_us"] / w["count"] if w["count"] else None,
        "split_rec": sb / sr if sr else None,
        # FY-R9's commit wait beyond its mean: the log2 histogram and the
        # roll-blocked tallies (a delta of 0 is dropped by the driver).
        "hist": d.get("flush_hist", {}),
        "roll_blocked": (m.get("one_contention_wal_roll_blocked_waits", 0),
                         m.get("one_contention_wal_roll_blocked_wait_us", 0)),
    }


def fmt(v, nd=0):
    return "-" if v is None else f"{v:,.{nd}f}"


def main():
    # The archive keeps the passes gzipped: either form is read.
    passes = [[json.loads(line) for line in (gzip.open(p, "rt") if p.endswith(".gz") else open(p))]
              for p in sys.argv[1:]]
    by = defaultdict(dict)  # (cell, dur, arm) -> {pass: figures}
    for i, runs in enumerate(passes):
        for r in runs:
            by[(r["cell"], r["dur"], r["arm"])][i] = figures(r)
    keys = sorted({(c, d) for c, d, _ in by}, key=lambda k: (["IB", "AI", "RI", "WR", "S5_1", "S5_4"].index(k[0]), k[1]))

    print(f"Median over {len(passes)} passes [min, max]:")
    print()
    print("| cell | dur | arm | throughput | client p99 ms | log a row | commit.wal_flush mean us | split a record |")
    print("|---|---|---|---|---|---|---|---|")
    for c, d in keys:
        for arm in ("off", "pack"):
            fs = list(by[(c, d, arm)].values())
            cells = []
            for f, nd in (("thru", 3 if c == "IB" else 0), ("p99_ms", 2), ("log_row", 0), ("flush_us", 0),
                          ("split_rec", 0)):
                vs = [x[f] for x in fs if x[f] is not None]
                cells.append("-" if not vs else
                             f"{fmt(statistics.median(vs), nd)} [{fmt(min(vs), nd)}, {fmt(max(vs), nd)}]")
            print(f"| {c} | {d} | {arm} | " + " | ".join(cells) + " |")
    print()
    print("`pack` / `off` a pass (each pass interleaves the two arms; IB's throughput is its time):")
    print()
    print("| cell | dur | throughput | client p99 | log a row | commit.wal_flush mean |")
    print("|---|---|---|---|---|---|")
    for c, d in keys:
        off, pk = by[(c, d, "off")], by[(c, d, "pack")]
        row = []
        for f in ("thru", "p99_ms", "log_row", "flush_us"):
            # Paired by pass: a cell missing from one pass shifts no other pair.
            rs = [pk[i][f] / off[i][f] for i in sorted(off.keys() & pk.keys())
                  if off[i][f] and pk[i][f] is not None]
            row.append("-" if not rs else ", ".join(f"{r:.3f}" for r in rs) + f" (median {statistics.median(rs):.3f})")
        print(f"| {c} | {d} | " + " | ".join(row) + " |")
    print()
    print("`commit.wal_flush` quantiles over the passes' summed histogram (us, log2 bucket's upper bound),")
    print("and the roll-blocked waits (count, us) a pass:")
    print()
    print("| cell | dur | arm | p50 | p95 | p99 | roll-blocked a pass |")
    print("|---|---|---|---|---|---|---|")
    for c, d in keys:
        for arm in ("off", "pack"):
            fs = [by[(c, d, arm)][i] for i in sorted(by[(c, d, arm)])]
            h = defaultdict(int)
            for x in fs:
                for k, v in x["hist"].items():
                    h[k] += v
            rb = ", ".join(f"{n} ({us:,})" for n, us in (x["roll_blocked"] for x in fs))
            print(f"| {c} | {d} | {arm} | {hist_q(h, .5)} | {hist_q(h, .95)} | {hist_q(h, .99)} | {rb} |")
    print()
    print("Waits, the last pass (ASH, 10 Hz, the cell's measured window):")
    for r in passes[-1]:
        ash = (r.get("d") or {}).get("ash") or []
        cnt = defaultdict(int)
        for a in ash:
            cnt[(a.get("class"), a.get("event"))] += 1
        n = sum(cnt.values())
        top = sorted(cnt.items(), key=lambda x: -x[1])[:5]
        print(f"- {r['cell']} {r['dur']} {r['arm']}: {n} samples; " +
              ", ".join(f"{e} ({k}) {v}" for (k, e), v in top))


if __name__ == "__main__":
    main()
