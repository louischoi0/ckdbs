#!/usr/bin/env python3
"""GA-S3's close tables over the interleaved passes of `ga_s3.py`
(`instructions/v3.6.0/workorder-ga-fixed-length-row-in-the-log.md` §5): per
unit (scenario 5 at a core count, or a phase of a width or spill cell),
durability and arm, the median over the passes and the pass range of GA-R7's
figures (throughput, the client's p99, the server's CPU a row) and GA-R2's
(the whole log a row, the commit wait); each pass's `B` / `A` ratio, whose
range is the unit's run-to-run spread; the commit wait's quantiles and the
roll-blocked tallies; arm B's row tallies; the last pass's ASH waits.

    ga_s3_report.py RUNS.jsonl
"""
import gzip
import json
import statistics
import sys
from collections import defaultdict

from fy_s0_report import hist_q
from fy_s3_report import fmt

ORDER = ["S5_1", "S5_4", "W16", "W64", "W256", "SP"]


def units(r):
    """(label, rows, seconds, client latency, delta) a run: scenario 5 whole, else one a phase."""
    if r["cell"].startswith("S5"):
        d = r.get("d") or {}
        mix = r.get("mix") or {}
        lat = mix.get("latency") or {}
        return [(r["cell"], d.get("meta", {}).get("commits", 0), d.get("wall_s"),
                 {k[:-3]: v for k, v in lat.items() if k.endswith("_us")}, d)]
    return [(f"{r['cell']} {name}", ph["rows"], ph["window_s"], ph.get("client_us") or {}, ph["d"])
            for name, ph in r["phases"].items()]


def figures(rows, secs, lat, d):
    m = d.get("meta", {})
    w = d.get("waits", {}).get("commit.wal_flush", {"count": 0, "total_us": 0})
    log = m.get("wal_append_lsn", 0)
    return {
        "thru": rows / secs if rows and secs else None,
        "p99_us": lat.get("p99"), "p50_us": lat.get("p50"), "lat": lat,
        "cpu_us": d["cpu_s"] * 1e6 / rows if rows and d.get("cpu_s") is not None else None,
        "log_row": log / rows if rows else None,
        "flush_us": w["total_us"] / w["count"] if w["count"] else None,
        "flush_n": w["count"], "flush_total_us": w["total_us"], "rows": rows, "log": log,
        "hist": d.get("flush_hist", {}),
        "roll_blocked": (m.get("contention_wal_roll_blocked_waits", 0),
                         m.get("contention_wal_roll_blocked_wait_us", 0)),
        "rolls": m.get("wal_rolls", 0),
        "packed": (m.get("wal_packed_row_records", 0), m.get("wal_packed_row_bytes", 0)),
        "verbatim": (m.get("wal_row_records", 0), m.get("wal_row_bytes", 0)),
        "split": m.get("wal_split_bytes", 0) + m.get("wal_packed_split_bytes", 0),
        "image": m.get("wal_image_bytes", 0) + m.get("wal_packed_image_bytes", 0),
        "ash": d.get("ash") or {},
    }


def spread(vs, nd=0, unit=""):
    """Median [min, max] with the unit in the cell (`bench/README.md`)."""
    vs = [v for v in vs if v is not None]
    return "-" if not vs else f"{fmt(statistics.median(vs), nd)} [{fmt(min(vs), nd)}, {fmt(max(vs), nd)}]{unit}"


def main():
    path = sys.argv[1]
    runs = [json.loads(line) for line in (gzip.open(path, "rt") if path.endswith(".gz") else open(path))]
    by = defaultdict(dict)  # (label, dur, arm) -> {pass: figures}
    for r in runs:
        for label, rows, secs, lat, d in units(r):
            f = figures(rows, secs, lat, d)
            f["load"], f["builders"] = r["load"][0], r["builders"]
            by[(label, r["dur"], r["arm"])][r["pass"]] = f
    keys = sorted({(u, d) for u, d, _ in by}, key=lambda k: (ORDER.index(k[0].split()[0]), k[0], k[1]))
    passes = max(len(v) for v in by.values())

    print(f"Median over the passes [min, max] (scenario 5: {passes} passes; a row is a commit there):")
    print()
    print("| unit | dur | arm | passes | throughput | client p50 | client p99 | server CPU a row "
          "| log a row | commit.wal_flush mean |")
    print("|---|---|---|---|---|---|---|---|---|---|")
    for u, d in keys:
        for arm in ("A", "B"):
            fs = list(by[(u, d, arm)].values())
            print(f"| {u} | {d} | {arm} | {len(fs)} | " + " | ".join(
                spread([x[f] for x in fs], nd, unit) for f, nd, unit in (
                    ("thru", 0, " rows/s"), ("p50_us", 0, " us"), ("p99_us", 0, " us"), ("cpu_us", 1, " us"),
                    ("log_row", 0, " B"), ("flush_us", 0, " us"))) + " |")
    print()
    print("The client's latency a statement (scenario 5: a transaction), the median over the passes of each quantile:")
    print()
    print("| unit | dur | arm | p0 | p25 | p50 | p95 | p99 | max |")
    print("|---|---|---|---|---|---|---|---|---|")
    for u, d in keys:
        for arm in ("A", "B"):
            fs = list(by[(u, d, arm)].values())
            qs = []
            for q in ("p0", "p25", "p50", "p95", "p99", "max"):
                vs = [x["lat"][q] for x in fs if x["lat"].get(q) is not None]
                qs.append("-" if not vs else f"{fmt(statistics.median(vs))} us")
            print(f"| {u} | {d} | {arm} | " + " | ".join(qs) + " |")
    print()
    print("`B` / `A` a pass, paired (each pass runs the two arms back to back; the order alternates by pass):")
    print()
    print("| unit | dur | throughput | client p99 | server CPU a row | log a row | commit.wal_flush mean |")
    print("|---|---|---|---|---|---|---|")
    for u, d in keys:
        a, b = by[(u, d, "A")], by[(u, d, "B")]
        row = []
        for f in ("thru", "p99_us", "cpu_us", "log_row", "flush_us"):
            rs = [b[i][f] / a[i][f] for i in sorted(a.keys() & b.keys()) if a[i][f] and b[i][f] is not None]
            row.append("-" if not rs else ", ".join(f"{x:.3f}" for x in rs) + f" (median {statistics.median(rs):.3f})")
        print(f"| {u} | {d} | " + " | ".join(row) + " |")
    print()
    print("`commit.wal_flush` over the passes summed: waits, total time, the quantiles (us, the log2 bucket's upper")
    print("bound), and the rolls and roll-blocked waits (count, us) a pass:")
    print()
    print("| unit | dur | arm | waits | total | mean | p50 | p95 | p99 | rolls a pass | roll-blocked a pass |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    for u, d in keys:
        for arm in ("A", "B"):
            fs = [by[(u, d, arm)][i] for i in sorted(by[(u, d, arm)])]
            h = defaultdict(int)
            for x in fs:
                for k, v in x["hist"].items():
                    h[k] += v
            n, tot = sum(x["flush_n"] for x in fs), sum(x["flush_total_us"] for x in fs)
            rb = ", ".join(f"{c} ({us:,})" for c, us in (x["roll_blocked"] for x in fs))
            print(f"| {u} | {d} | {arm} | {n:,} | {tot / 1e6:,.1f} s | {fmt(tot / n if n else None)} us | "
                  f"{fmt(hist_q(h, .5))} us | {fmt(hist_q(h, .95))} us | {fmt(hist_q(h, .99))} us | "
                  f"{', '.join(str(x['rolls']) for x in fs)} | {rb} |")
    print()
    print("Arm B's row records and undo appends, the passes summed (`wal_packed_row_*`, `wal_row_*`):")
    print()
    print("| unit | dur | rows | log | packed records | packed bytes | logged as the row kind | their share of the log "
          "| a packed record |")
    print("|---|---|---|---|---|---|---|---|---|")
    for u, d in keys:
        fs = list(by[(u, d, "B")].values())
        rows, log = sum(x["rows"] for x in fs), sum(x["log"] for x in fs)
        pr, pb = sum(x["packed"][0] for x in fs), sum(x["packed"][1] for x in fs)
        vr, vb = sum(x["verbatim"][0] for x in fs), sum(x["verbatim"][1] for x in fs)
        print(f"| {u} | {d} | {rows:,} | {log:,} B | {pr:,} | {pb:,} B | {vr:,} ({vb:,} B) | "
              f"{100 * (pb + vb) / log if log else 0:.1f} % | {fmt(pb / pr if pr else None, 1)} B |")
    print()
    print("The log by class, bytes a row, the passes pooled (arm A has no row tally: its row records are its")
    print("untallied remainder less arm B's, which is every record that is neither a row's, a split nor an image):")
    print()
    print("| unit | dur | arm | the whole log | row records and undo appends | splits | page images | everything else |")
    print("|---|---|---|---|---|---|---|---|")
    for u, d in keys:
        pooled = {}
        for arm in ("A", "B"):
            fs = list(by[(u, d, arm)].values())
            n = sum(x["rows"] for x in fs) or 1
            pooled[arm] = {k: sum(x[k] for x in fs) / n for k in ("log", "split", "image")}
            pooled[arm]["row"] = sum(x["packed"][1] + x["verbatim"][1] for x in fs) / n
        b = pooled["B"]
        rest = b["log"] - b["row"] - b["split"] - b["image"]
        a = pooled["A"]
        a_row = a["log"] - a["split"] - a["image"] - rest
        print(f"| {u} | {d} | A | {a['log']:,.0f} B | {a_row:,.0f} B (read) | {a['split']:,.0f} B | {a['image']:,.0f} B | "
              f"{rest:,.0f} B (taken as B's) |")
        print(f"| {u} | {d} | B | {b['log']:,.0f} B | {b['row']:,.0f} B | {b['split']:,.0f} B | {b['image']:,.0f} B | "
              f"{rest:,.0f} B |")
    print()
    print("The host's 1-min load at each run's start, by pass (`builders`, the compilers and `ctest`s running, in")
    print("parentheses where not 0):")
    print()
    print("| cell | dur | arm | load a pass |")
    print("|---|---|---|---|")
    seen = set()
    for u, d in keys:
        cell = u.split()[0]
        if (cell, d) in seen:
            continue
        seen.add((cell, d))
        for arm in ("A", "B"):
            ps = by[(u, d, arm)]
            print(f"| {cell} | {d} | {arm} | " + ", ".join(
                ps[i]["load"] + (f" ({ps[i]['builders']})" if ps[i]["builders"] else "") for i in sorted(ps)) + " |")
    print()
    print("Waits (ASH, 10 Hz, the unit's measured window), each unit's last pass: samples, the shares by class, the")
    print("five largest events, and the samples by core where there is more than one:")
    for u, d in keys:
        for arm in ("A", "B"):
            ps = by[(u, d, arm)]
            x = ps[max(ps)]
            cnt, cls_n, core_n = defaultdict(int), defaultdict(int), defaultdict(lambda: defaultdict(int))
            for k, v in x["ash"].items():
                core, state, event, cls = k.split("|")
                cnt[(cls, event)] += v
                cls_n[cls] += v
                core_n[core][event] += v
            n = sum(cnt.values())
            top = sorted(cnt.items(), key=lambda kv: -kv[1])[:5]
            shares = ", ".join(f"{c} {100 * v / n:.0f} %" for c, v in sorted(cls_n.items(), key=lambda kv: -kv[1]))
            print(f"- {u} {d} {arm} (pass {max(ps) + 1} of {len(ps)}): {n} samples; by class {shares}; "
                  + ", ".join(f"{e} ({c}) {v}" for (c, e), v in top))
            if len(core_n) > 1:
                print("  - by core: " + "; ".join(
                    f"core {c}: {sum(ev.values())} (" + ", ".join(
                        f"{e} {v}" for e, v in sorted(ev.items(), key=lambda kv: -kv[1])[:3]) + ")"
                    for c, ev in sorted(core_n.items())))


if __name__ == "__main__":
    main()
