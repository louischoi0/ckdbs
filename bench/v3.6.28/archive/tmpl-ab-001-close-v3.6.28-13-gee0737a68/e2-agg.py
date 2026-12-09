#!/usr/bin/env python3
"""E2: the server's hardware counters (perf stat, 50 s inside the measured window) beside the driver's figures.
A transaction's share is counter / (the cell's tps x the perf window's seconds): the window is 50 s of the 60 s measured."""
import json, re
from pathlib import Path
R = Path.home() / "bench-runs" / "tmpl-ab-001-close" / "runs"
EV = ["instructions", "cycles", "cache-misses", "dTLB-load-misses", "mem_load_retired.l2_miss", "mem_load_retired.l3_miss"]
rows = {}
for rep in (1, 2):
    for arm in "ABC":
        tag = f"E2-C02m-{arm}-r{rep}"
        d = R / tag
        if not (d / "perfstat.txt").exists() or not (d / "driver.json").exists():
            print(f"{tag}: missing")
            continue
        c, secs, mux = {}, None, {}
        for ln in (d / "perfstat.txt").read_text().splitlines():
            m = re.match(r"\s*([\d,]+)\s+cpu_core/([^/]+)/\s*(?:#.*?)?(?:\(([\d.]+)%\))?\s*$", ln)
            if m:
                c[m.group(1 + 1)] = int(m.group(1).replace(",", ""))
                mux[m.group(2)] = m.group(3) or "100"
            m = re.match(r"\s*([\d.]+) seconds time elapsed", ln)
            if m:
                secs = float(m.group(1))
        drv = json.load(open(d / "driver.json"))
        commits = sum(v["commits"] for v in drv["tx"].values())
        w = (drv["window"]["end_unix_ns"] - drv["window"]["start_unix_ns"]) / 1e9
        tps = commits / w
        tx = tps * secs
        rows[(arm, rep)] = dict(tag=tag, nopm=drv["throughput"]["nopm"], tps=tps, secs=secs, tx=tx, c=c, mux=mux,
                                dl_p50=drv["tx"]["delivery"]["p50_ms"], dl_p99=drv["tx"]["delivery"]["p99_ms"],
                                cpu_tx=json.load(open(d / "cpu.json"))["server_cpu_us"] / commits)
print("| rep | arm | NOPM | server CPU a transaction | Delivery p50 | instructions a transaction | cycles a transaction | instructions a cycle | LLC misses a transaction | L2 load misses a transaction | L3 load misses a transaction | dTLB load misses a transaction | counted share of the window (min) |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
for (arm, rep), r in sorted(rows.items(), key=lambda k: (k[0][1], k[0][0])):
    c, tx = r["c"], r["tx"]
    g = lambda e: c.get(e, 0) / tx
    print(f"| {rep} | {arm} | {r['nopm']:,.0f} NOPM | {r['cpu_tx']:.0f} us | {r['dl_p50']:.1f} ms | {g('instructions'):,.0f} instr | {g('cycles'):,.0f} cycles | "
          f"{c['instructions'] / c['cycles']:.3f} | {g('cache-misses'):,.0f} misses | {g('mem_load_retired.l2_miss'):,.0f} misses | {g('mem_load_retired.l3_miss'):,.0f} misses | "
          f"{g('dTLB-load-misses'):,.1f} misses | {min(float(v) for v in r['mux'].values()):.1f} % |")
print()
print("| rep | arm / A | instructions a transaction | cycles a transaction | instructions a cycle | LLC misses a transaction | L2 load misses a transaction | L3 load misses a transaction | dTLB load misses a transaction |")
print("|---|---|---|---|---|---|---|---|---|")
for rep in (1, 2):
    a = rows.get(("A", rep))
    if not a:
        continue
    for arm in "BC":
        r = rows.get((arm, rep))
        if not r:
            continue
        q = lambda e: (r["c"][e] / r["tx"]) / (a["c"][e] / a["tx"])
        ipc = (r["c"]["instructions"] / r["c"]["cycles"]) / (a["c"]["instructions"] / a["c"]["cycles"])
        print(f"| {rep} | {arm}/A | {q('instructions'):.3f} | {q('cycles'):.3f} | {ipc:.3f} | {q('cache-misses'):.3f} | {q('mem_load_retired.l2_miss'):.3f} | {q('mem_load_retired.l3_miss'):.3f} | {q('dTLB-load-misses'):.3f} |")
