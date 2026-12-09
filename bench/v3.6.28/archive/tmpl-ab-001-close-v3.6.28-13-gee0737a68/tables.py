#!/usr/bin/env python3
"""Read-only: the results file's tables from summary.json and the per-run driver.json, as markdown.
In the archive directory: python3 -I tables.py <name>   (names: cells, ratios, lat-medians, lat-range, delivery-reps, e1-cells)
summary.json is the rig's agg.py output (one entry per cell-arm-rep, the driver's own figures)."""
import json, statistics as st, sys, os

HERE = os.path.dirname(os.path.abspath(__file__))
S = json.load(open(f"{HERE}/summary.json"))
CELLS = ("C02m", "C04m", "C02x")
TYPES = ("new_order", "payment", "order_status", "delivery", "stock_level")
TNAME = {"new_order": "NewOrder", "payment": "Payment", "order_status": "OrderStatus", "delivery": "Delivery (queued)", "stock_level": "StockLevel"}
PCT = (("p50_ms", "p50"), ("p90_ms", "p90"), ("p95_ms", "p95"), ("p99_ms", "p99"), ("p999_ms", "p99.9"), ("max_ms", "max"), ("mean_ms", "mean"))


def reps(case, arm):
    return [S[f"{case}-{arm}-r{i}"] for i in (1, 2, 3) if f"{case}-{arm}-r{i}" in S]


def outside(av, bv):
    ma, mb = st.median(av), st.median(bv)
    return ("below" if max(bv) < min(av) else "above" if min(bv) > max(av) else
            "median below" if mb < min(av) else "median above" if mb > max(av) else "inside")


def cells():
    o = ["| cell | rep (order) | arm | NOPM | tps (all commits) | server CPU a transaction | server cores busy | aborts | failed | checks | load1 before |", "|---|---|---|---|---|---|---|---|---|---|---|"]
    for case in CELLS:
        for rep in (1, 2, 3):
            for arm in ("AB" if rep % 2 else "BA"):
                r = S[f"{case}-{arm}-r{rep}"]
                o.append(f"| {case} | {rep} ({'AB' if rep % 2 else 'BA'}{', ASH' if rep == 3 else ''}) | {arm} | {r['nopm']:,.0f} NOPM | {r['tps']:,.0f} tps | {r['cpu_tx']:,.0f} us | {r['cpu_cores']:.2f} cores | "
                         f"{sum(r['aborts'].values())} aborts | {r['failed']} failed | {'pass' if r['checks'] else 'FAIL'} | {r['host']['loadavg'][0]:.2f} |")
    return "\n".join(o)


def ratios():
    o = ["| cell | metric | A reps 1-3 | B reps 1-3 | B/A per rep (ratio) | B/A of medians (ratio) | A's own spread (max/min - 1) | B's own spread |", "|---|---|---|---|---|---|---|---|"]
    for case in CELLS:
        a, b = reps(case, "A"), reps(case, "B")
        for m, lab, unit in (("nopm", "NOPM", " NOPM"), ("tps", "tps", " tps"), ("cpu_tx", "server CPU a transaction", " us"), ("cpu_cores", "server cores busy", " cores")):
            av, bv = [r[m] for r in a], [r[m] for r in b]
            f = (lambda x: f"{x:,.2f}") if m == "cpu_cores" else (lambda x: f"{x:,.0f}")
            o.append(f"| {case} | {lab} | {', '.join(f(x) + unit for x in av)} | {', '.join(f(x) + unit for x in bv)} | {', '.join(f'{y / x:.3f}' for x, y in zip(av, bv))} | "
                     f"{st.median(bv) / st.median(av):.3f} | {max(av) / min(av) - 1:.1%} | {max(bv) / min(bv) - 1:.1%} |")
    return "\n".join(o)


def lat_medians(case):
    o = [f"| type | arm | commits (median of 3 reps) | p50 | p90 | p95 | p99 | p99.9 | max | mean |", "|---|---|---|---|---|---|---|---|---|---|"]
    for t in TYPES:
        for arm in "AB":
            rs = reps(case, arm)
            cm = int(st.median(r["tx"][t]["commits"] for r in rs))
            cols = " | ".join(f"{st.median(r['tx'][t][k] for r in rs):,.3f} ms" for k, _ in PCT)
            o.append(f"| {TNAME[t]} | {arm} | {cm:,} commits | {cols} |")
    return "\n".join(o)


def lat_range(case):
    o = ["| type | percentile | A reps 1-3 | B reps 1-3 | B/A of medians (ratio) | B outside A's range |", "|---|---|---|---|---|---|"]
    a, b = reps(case, "A"), reps(case, "B")
    for t in TYPES:
        for k, lab in PCT:
            av, bv = [r["tx"][t][k] for r in a], [r["tx"][t][k] for r in b]
            o.append(f"| {TNAME[t]} | {lab} | {' / '.join(f'{x:,.3f} ms' for x in av)} | {' / '.join(f'{x:,.3f} ms' for x in bv)} | {st.median(bv) / st.median(av):.3f} | {outside(av, bv)} |")
    return "\n".join(o)


def bar(case):
    """the bar's own columns only: p50 and p99 of each type, and the arms' throughput."""
    o = ["| type | p50, A reps 1-3 | p50, B reps 1-3 | p50: B outside A's range | p99, A reps 1-3 | p99, B reps 1-3 | p99: B outside A's range |", "|---|---|---|---|---|---|---|"]
    a, b = reps(case, "A"), reps(case, "B")
    for t in TYPES:
        row = [TNAME[t]]
        for k in ("p50_ms", "p99_ms"):
            av, bv = [r["tx"][t][k] for r in a], [r["tx"][t][k] for r in b]
            row += [" / ".join(f"{x:,.3f} ms" for x in av), " / ".join(f"{x:,.3f} ms" for x in bv), outside(av, bv)]
        o.append("| " + " | ".join(row) + " |")
    return "\n".join(o)


def e1_cells():
    o = ["| rep (order) | arm | NOPM | tps (all commits) | server CPU a transaction | server cores busy | aborts | failed | checks | load1 before |", "|---|---|---|---|---|---|---|---|---|---|"]
    for rep, order in ((1, "ABC"), (2, "CBA")):
        for arm in order:
            tag = f"E1-C02m-{arm}-r{rep}"
            d = json.load(open(f"{HERE}/{tag}/driver.json")); cpu = json.load(open(f"{HERE}/{tag}/cpu.json"))["server_cpu_us"]
            host = json.load(open(f"{HERE}/{tag}/host.json")); chk = all(c["ok"] for c in json.load(open(f"{HERE}/{tag}/checks.json")))
            n = sum(v["commits"] for v in d["tx"].values())
            o.append(f"| {rep} ({order}{', ASH' if rep == 2 else ''}) | {arm} | {d['throughput']['nopm']:,.0f} NOPM | {n / d['measure_s']:,.0f} tps | {cpu / n:,.0f} us | {cpu / 1e6 / d['measure_s']:.2f} cores | "
                     f"{sum(d['aborts'].values())} aborts | {d['failed']} failed | {'pass' if chk else 'FAIL'} | {host['loadavg'][0]:.2f} |")
    return "\n".join(o)


def e1_lat():
    o = ["| type | percentile | A rep 1 / rep 2 | B rep 1 / rep 2 | C rep 1 / rep 2 |", "|---|---|---|---|---|"]
    D = {(arm, rep): json.load(open(f"{HERE}/E1-C02m-{arm}-r{rep}/driver.json"))["tx"] for arm in "ABC" for rep in (1, 2)}
    for t in TYPES:
        for k, lab in (("p50_ms", "p50"), ("p90_ms", "p90"), ("p95_ms", "p95"), ("p99_ms", "p99"), ("p999_ms", "p99.9"), ("max_ms", "max"), ("mean_ms", "mean")):
            o.append(f"| {TNAME[t]} | {lab} | " + " | ".join(f"{D[(arm, 1)][t][k]:,.3f} ms / {D[(arm, 2)][t][k]:,.3f} ms" for arm in "ABC") + " |")
    return "\n".join(o)


if __name__ == "__main__":
    n = sys.argv[1]
    print({"cells": cells, "ratios": ratios, "e1-cells": e1_cells, "e1-lat": e1_lat}.get(n, lambda: "")() if n in ("cells", "ratios", "e1-cells", "e1-lat") else
          {"lat-medians": lat_medians, "lat-range": lat_range, "bar": bar}[n](sys.argv[2]))
