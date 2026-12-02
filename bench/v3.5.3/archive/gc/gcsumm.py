#!/usr/bin/env python3
"""gcsumm.py <cell-dir> [<cell-dir> ...] [--json out.json]: GC's cells as markdown tables.

Reads what cell.sh keeps: eqbench's JSON (the `mix` phase), window.json (the
window's bounds, the harness's CPU share, the waits) and gcsamples.jsonl (the
1 Hz spans, histograms, meta fields and threads). Every span figure is the
delta between the first and the last sample inside the window, so it is over
the same seconds for every cell. Times are microseconds unless a column says
otherwise.
"""
import json, os, sys

SPANS = ("w1_drain", "w2_flush", "w3_sync_wait", "w4_sync", "w5_resume")
# The regimes the census read the wait in (gc-s0-census.md 2.B.4), by log2-us bucket.
REGIMES = (("under 512 us", 0, 8), ("512 us to 8.2 ms", 9, 12), ("8.2 to 16.4 ms", 13, 13),
           ("16.4 to 262 ms", 14, 17), ("262 ms and over", 18, 31))


def load(d):
    c = {"tag": os.path.basename(d.rstrip("/")), "dir": d}
    c["rc"] = open(d + "/rc").read().strip() if os.path.exists(d + "/rc") else "no rc"
    o = json.load(open(d + "/out.json"))
    m = next(p for p in o["phases"] if p["name"] == "mix")
    c.update(tps=m["throughput_ops"], ops=m["latency"]["ops"], lat=m["latency"], wall=m["wall_s"],
             cpu=m["server_cpu_us_per_op"], failed=o["meta"]["mix"]["transactions_failed"],
             load_s=o["meta"]["load_seconds"], checks=sum(1 for k in o["checks"] if k["ok"]), nchecks=len(o["checks"]),
             events={e["name"]: e["total_us"] / m["latency"]["ops"] for e in m["events"] if e["total_us"] > 0})
    w = json.load(open(d + "/window.json"))
    c["window"] = {k: w.get(k) for k in ("window_s", "window_start_unix", "governor", "server_khz_start",
                                         "server_khz_end", "harness_share")}
    c["ash"], c["kds"] = w.get("ash"), w.get("kds")
    t0, t1 = w["window_start_unix"], w["window_start_unix"] + w["window_s"]
    S = [json.loads(line) for line in open(d + "/gcsamples.jsonl")]
    c["sample_errors"] = sum(1 for s in S if "err" in s)
    S = [s for s in S if "err" not in s and t0 <= s["t"] <= t1]
    c["samples"] = len(S)
    if len(S) >= 2:
        c.update(reduce(S))
    return c


def spans_of(s):
    return {(r[0], r[1]): r[2:] for r in s["spans"]}


def hist_of(s):
    return {(r[0], r[1], r[2]): r[3] for r in s["hist"]}


def meta_of(s, k):
    v = s["meta"].get(k)
    return int(v) if v is not None and v.lstrip("-").isdigit() else 0


def reduce(S):
    a, b = S[0], S[-1]
    dt = b["t"] - a["t"]
    sa, sb = spans_of(a), spans_of(b)
    d = {k: [v[0] - sa.get(k, (0, 0, 0))[0], v[1] - sa.get(k, (0, 0, 0))[1], v[2]] for k, v in sb.items()}  # count, total_us, max_us
    ha, hb = hist_of(a), hist_of(b)
    dh = {k: v - ha.get(k, 0) for k, v in hb.items() if v - ha.get(k, 0)}
    cores = sorted({k[0] for k in d if k[0] is not None})
    out = {"dt": dt, "cores": cores, "spans": {f"{k[0]}|{k[1]}": v for k, v in d.items()}}
    tot = lambda name, i=1: d.get((None, name), [0, 0, 0])[i]  # noqa: E731
    commits = tot("commits", 0)
    whole = sum(tot(s) for s in SPANS)
    out.update(commits=commits, whole_us=whole, unattributed=tot("unattributed", 0), unattributed_us=tot("unattributed"),
               written_before_drain=tot("written_before_drain", 0), roll_overlapped=tot("roll_overlapped", 0),
               roll_overlapped_us=tot("roll_overlapped"), releasing_syncs=tot("releasing_syncs", 0),
               flush_write=d.get((None, "flush_write"), [0, 0, 0]), device_write=d.get((None, "device_write"), [0, 0, 0]),
               device_sync=d.get((None, "device_sync"), [0, 0, 0]))
    out["span_us"] = {s: tot(s) for s in SPANS}
    out["span_max_us"] = {s: tot(s, 2) for s in SPANS}
    # Each span's time by regime, a bucket at 1.44 times its lower bound (the
    # geometric middle of a log2 bucket), scaled to the span's exact total.
    reg = {}
    for s in list(SPANS) + ["device_sync", "device_write"]:
        by = {}
        for (core, span, bucket), n in dh.items():
            if span == s and (core is not None or s.startswith("device_")):
                by[bucket] = by.get(bucket, 0) + n
        est = {k: n * 1.44 * (1 << k if k else 1) for k, n in by.items()}
        scale = (d.get((None, s), [0, 0, 0])[1] / sum(est.values())) if sum(est.values()) else 0
        reg[s] = [[sum(n for k, n in by.items() if lo <= k <= hi), sum(e for k, e in est.items() if lo <= k <= hi) * scale]
                  for _, lo, hi in REGIMES]
    out["regimes"] = reg
    # The instance's WAL and contention fields over the window.
    dm = lambda k: meta_of(b, k) - meta_of(a, k)  # noqa: E731
    out["meta"] = {k: dm(k) for k in b["meta"] if k.startswith(("wal_", "contention_")) and dm(k)}
    out["meta_core"] = b["meta"].get("core")
    # Threads: on-CPU and run-queue wait over the window, by name.
    th = {}
    for tid, t in b["threads"].items():
        p = a["threads"].get(tid)
        if p is None:
            continue
        e = th.setdefault(t[0], [0, 0, 0, 0])
        e[0] += 1
        e[1] += t[2] - p[2]
        e[2] += t[3] - p[3]
        e[3] += t[4] - p[4]
    out["threads"] = th  # name: threads, on-CPU ns, run-queue wait ns, timeslices
    # Per second: the syncs and each span's time, for the slow seconds' share.
    per = []
    for x, y in zip(S, S[1:]):
        sx, sy = spans_of(x), spans_of(y)
        g = lambda name, i: sy.get((None, name), [0, 0, 0])[i] - sx.get((None, name), [0, 0, 0])[i]  # noqa: E731
        per.append({"syncs": g("device_sync", 0) / (y["t"] - x["t"]), "commits": g("commits", 0),
                    **{s: g(s, 1) for s in SPANS}})
    out["per_second"] = per
    return out


def pct(a, b):
    return f"{100 * a / b:.0f} %" if b else "-"


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    js = sys.argv[sys.argv.index("--json") + 1] if "--json" in sys.argv else None
    if js:
        args.remove(js)
    cells = []
    for d in args:
        try:
            cells.append(load(d))
        except Exception as e:  # a cell with no result is a row that says so
            cells.append({"tag": os.path.basename(d.rstrip("/")), "error": repr(e)})
    ms = lambda us: f"{us / 1000:.2f}"  # noqa: E731
    print("| cell | tps | p0 ms | p25 | p50 | p95 | p99 | max | server CPU us/op | failed | checks | harness share | samples | rc |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for c in cells:
        if "tps" not in c:
            print(f"| {c['tag']} | no result: {c.get('error', '')} | | | | | | | | | | | | |")
            continue
        L, w = c["lat"], c["window"]
        print(f"| {c['tag']} | {c['tps']:.0f} | {ms(L['p0_us'])} | {ms(L['p25_us'])} | {ms(L['p50_us'])} | {ms(L['p95_us'])} | {ms(L['p99_us'])} | "
              f"{ms(L['max_us'])} | {c['cpu']:.0f} | {c['failed']} | {c['checks']}/{c['nchecks']} | "
              f"{100 * (w['harness_share'] or 0):.1f} % | {c['samples']} | {c['rc']} |")
    ok = [c for c in cells if c.get("commits")]
    print("\n| cell | parked commits/s | wait us a commit | w1_drain | w2_flush | w3_sync_wait | w4_sync | w5_resume | outside the sync | unattributed | written before drain | roll overlapped: commits, time | commits a releasing sync |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for c in ok:
        n, whole, s = c["commits"], c["whole_us"], c["span_us"]
        cols = " | ".join(f"{s[k] / n:.0f} ({pct(s[k], whole)})" for k in SPANS)
        print(f"| {c['tag']} | {n / c['dt']:.0f} | {whole / n:.0f} | {cols} | {(whole - s['w4_sync']) / n:.0f} ({pct(whole - s['w4_sync'], whole)}) | "
              f"{pct(c['unattributed'], n + c['unattributed'])} | {pct(c['written_before_drain'], n)} | "
              f"{pct(c['roll_overlapped'], n + c['unattributed'])}, {pct(c['roll_overlapped_us'], whole + c['unattributed_us'])} | "
              f"{n / c['releasing_syncs'] if c['releasing_syncs'] else 0:.2f} |")
    print("\n| cell | device syncs/s | a sync us (mean, max) | device writes/s | a write us (mean, max) | wait-outs/s | a wait-out us | wait-out us a commit | drain latch wait us a commit | rolls | roll hold us (sum, max) | waits us/op: commit.wal_flush, sched.run_queue, app.lock_wait |")
    print("|---|---|---|---|---|---|---|---|---|---|---|---|")
    for c in ok:
        m, dt, n = c["meta"], c["dt"], c["commits"]
        ds, dw = c["device_sync"], c["device_write"]
        wo, wous = m.get("contention_wal_flush_wait_outs", 0), m.get("contention_wal_flush_wait_out_us", 0)
        ev = c["events"]
        print(f"| {c['tag']} | {ds[0] / dt:.0f} | {ds[1] / ds[0] if ds[0] else 0:.0f}, {ds[2]} | {dw[0] / dt:.0f} | "
              f"{dw[1] / dw[0] if dw[0] else 0:.0f}, {dw[2]} | {wo / dt:.0f} | {wous / wo if wo else 0:.0f} | {wous / n:.1f} | "
              f"{m.get('contention_wal_drain_latch_wait_us', 0) / n:.1f} | {m.get('wal_rolls', 0)} | "
              f"{m.get('wal_roll_hold_us', 0)}, {b_meta_max(c)} | {ev.get('commit.wal_flush', 0):.0f}, {ev.get('sched.run_queue', 0):.0f}, {ev.get('app.lock_wait', 0):.0f} |")
    print("\nEach span's commits and time by regime (a bucket's time estimated at 1.44 times its lower bound, scaled to the span's total):\n")
    print("| cell | span | " + " | ".join(r[0] for r in REGIMES) + " |")
    print("|---|---|" + "---|" * len(REGIMES))
    for c in ok:
        for s in list(SPANS) + ["device_sync"]:
            R = c["regimes"][s]
            nn, tt = sum(r[0] for r in R), sum(r[1] for r in R)
            print(f"| {c['tag']} | {s} | " + " | ".join(f"{pct(r[0], nn)} of n, {pct(r[1], tt)} of time" for r in R) + " |")
    print("\n| cell | core | commits | wait us a commit | w1 | w2 | w3 | w4 | w5 |")
    print("|---|---|---|---|---|---|---|---|---|")
    for c in ok:
        for core in c["cores"]:
            g = lambda name, i=1: c["spans"].get(f"{core}|{name}", [0, 0, 0])[i]  # noqa: E731
            n = g("commits", 0)
            if n:
                print(f"| {c['tag']} | {core} | {n} | {sum(g(s) for s in SPANS) / n:.0f} | " + " | ".join(f"{g(s) / n:.0f}" for s in SPANS) + " |")
    print("\n| cell | seconds | slow seconds (under 1,000 syncs) | their commits | their share of each span's time: w1, w2, w3, w4, w5 | syncs/s min, median, max |")
    print("|---|---|---|---|---|---|")
    for c in ok:
        P = c["per_second"]
        slow = [p for p in P if p["syncs"] < 1000]
        sy = sorted(p["syncs"] for p in P)
        sh = ", ".join(pct(sum(p[s] for p in slow), sum(p[s] for p in P)) for s in SPANS)
        print(f"| {c['tag']} | {len(P)} | {len(slow)} | {pct(sum(p['commits'] for p in slow), sum(p['commits'] for p in P))} | {sh} | "
              f"{sy[0]:.0f}, {sy[len(sy) // 2]:.0f}, {sy[-1]:.0f} |")
    print("\n| cell | thread name: threads, on-CPU % of one CPU, run-queue wait ms a second, timeslices/s |")
    print("|---|---|")
    for c in ok:
        dt = c["dt"]
        by = "; ".join(f"{n} x{e[0]}: {e[1] / dt / 1e7:.0f} %, {e[2] / dt / 1e6:.1f}, {e[3] / dt:.0f}"
                       for n, e in sorted(c["threads"].items(), key=lambda x: -x[1][1]) if e[1] / dt / 1e7 >= 0.5)
        print(f"| {c['tag']} | {by} |")
    if js:
        json.dump(cells, open(js, "w"), indent=1)


def b_meta_max(c):
    """The longest roll hold is a high-water mark, not a delta: read from the cell's last sample."""
    try:
        last = None
        for line in open(c["dir"] + "/gcsamples.jsonl"):
            s = json.loads(line)
            if "err" not in s:
                last = s
        return int(last["meta"].get("wal_roll_hold_max_us", 0))
    except Exception:
        return 0


main()
