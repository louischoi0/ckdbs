#!/usr/bin/env python3
"""TMPL-AB-001 close: summary.json and the tables of the results file, from runs/<cell>-<arm>-r<n>/."""
import collections, glob, json, os, statistics as st
B = os.path.expanduser("~/bench-runs/tmpl-ab-001-close")
R = B + "/runs"
CELLS = ("C02m", "C04m", "C02x")
TYPES = ("new_order", "payment", "order_status", "delivery", "stock_level")
rows = {}
for d in sorted(glob.glob(R + "/C0*-*-r*")):
    tag = os.path.basename(d)
    case, arm, rep = tag.split("-")
    if not (os.path.exists(d + "/driver.json") and os.path.exists(d + "/cpu.json") and os.path.exists(d + "/checks.json")):
        print("INCOMPLETE", tag)
        continue
    dr = json.load(open(d + "/driver.json"))
    cpu = json.load(open(d + "/cpu.json"))["server_cpu_us"]
    tx = dr["tx"]
    tot = sum(v["commits"] for v in tx.values())
    secs = dr["measure_s"]
    host = json.load(open(d + "/host.json"))
    rows[tag] = {"case": case, "arm": arm, "rep": int(rep[1:]), "nopm": dr["throughput"]["nopm"], "tpm": dr["throughput"]["tpm"],
                 "commits": tot, "tps": tot / secs, "cpu_tx": cpu / tot, "cpu_cores": cpu / 1e6 / secs, "failed": dr["failed"],
                 "aborts": dr["aborts"], "tx": tx, "checks": all(c["ok"] for c in json.load(open(d + "/checks.json"))),
                 "templates": dr.get("templates"), "client_cpu_us_per_tx": dr.get("client_cpu_us_per_tx"), "host": host,
                 "window": dr["window"], "seed": dr["seed"], "terminals": dr["terminals"], "warehouses": dr["warehouses"]}
json.dump(rows, open(B + "/summary.json", "w"), indent=1)
S = rows
def reps(case, arm):
    return [S[f"{case}-{arm}-r{i}"] for i in (1, 2, 3) if f"{case}-{arm}-r{i}" in S]

print("## cells")
print("| cell | rep (order) | arm | NOPM | tps (all commits) | server CPU a transaction | server cores busy | aborts | failed | checks | load1 before |")
print("|---|---|---|---|---|---|---|---|---|---|---|")
for case in CELLS:
    for rep in (1, 2, 3):
        for arm in ("AB" if rep % 2 else "BA"):
            r = S.get(f"{case}-{arm}-r{rep}")
            if not r: continue
            ab = sum(r["aborts"].values())
            print(f"| {case} | {rep} ({'AB' if rep % 2 else 'BA'}{', ASH' if rep == 3 else ''}) | {arm} | {r['nopm']:,.0f} NOPM | {r['tps']:,.0f} tps | {r['cpu_tx']:,.0f} us | {r['cpu_cores']:.2f} cores | {ab} aborts | {r['failed']} failed | {'pass' if r['checks'] else 'FAIL'} | {r['host']['loadavg'][0]:.2f} |")
print()
print("## ratios")
print("| cell | metric | A reps | B reps | B/A per rep | B/A of medians | A spread (max/min-1) | B spread |")
print("|---|---|---|---|---|---|---|---|")
for case in CELLS:
    a, b = reps(case, "A"), reps(case, "B")
    if len(a) < 1 or len(a) != len(b): continue
    for m, lab, unit in (("nopm", "NOPM", ""), ("tps", "tps", ""), ("cpu_tx", "server CPU a transaction", " us"), ("cpu_cores", "server cores busy", "")):
        av, bv = [r[m] for r in a], [r[m] for r in b]
        f = (lambda x: f"{x:,.2f}") if m == "cpu_cores" else (lambda x: f"{x:,.0f}")
        print(f"| {case} | {lab} | {', '.join(f(x) + unit for x in av)} | {', '.join(f(x) + unit for x in bv)} | {', '.join(f'{y / x:.3f}' for x, y in zip(av, bv))} | {st.median(bv) / st.median(av):.3f} | {max(av) / min(av) - 1:.1%} | {max(bv) / min(bv) - 1:.1%} |")
print()
print("## latency by type: per rep, ms")
print("| cell | type | pct | A reps | B reps | A median | B median | B/A of medians | B outside A's range |")
print("|---|---|---|---|---|---|---|---|---|")
for case in CELLS:
    a, b = reps(case, "A"), reps(case, "B")
    if not a or len(a) != len(b): continue
    for t in TYPES:
        for k in ("p50_ms", "p90_ms", "p95_ms", "p99_ms", "p999_ms", "max_ms", "mean_ms"):
            av, bv = [r["tx"][t][k] for r in a], [r["tx"][t][k] for r in b]
            ma, mb = st.median(av), st.median(bv)
            out = "below" if max(bv) < min(av) else "above" if min(bv) > max(av) else "median below" if mb < min(av) else "median above" if mb > max(av) else "inside"
            print(f"| {case} | {t} | {k[:-3]} | {' / '.join(f'{x:.3f} ms' for x in av)} | {' / '.join(f'{x:.3f} ms' for x in bv)} | {ma:.3f} ms | {mb:.3f} ms | {mb / ma:.3f} | {out} |")
print()
print("## commits by type, medians; templates counters; client CPU")
for case in CELLS:
    for arm in "AB":
        rs = reps(case, arm)
        if not rs: continue
        print(case, arm, {t: int(st.median(r["tx"][t]["commits"] for r in rs)) for t in TYPES},
              "templates", [(r["templates"] or {}).get("counts") for r in rs], "registered", [(r["templates"] or {}).get("registered") for r in rs],
              "client_cpu_us_per_tx", [round(r["client_cpu_us_per_tx"], 1) for r in rs])
print()
print("## waits, last rep (r3): wait_stats delta over the window, and ASH samples")
for case in CELLS:
    for arm in "AB":
        d = f"{R}/{case}-{arm}-r3"
        if not os.path.exists(d + "/collect.json"): continue
        c = json.load(open(d + "/collect.json"))
        s = collections.defaultdict(lambda: [0, 0])
        e = {(r[0], r[1]): r for r in c["engine_start"]["wait_stats"]}
        for r in c["engine_end"]["wait_stats"]:
            b = e.get((r[0], r[1]))
            s[(r[1], r[2])][0] += r[3] - (b[3] if b else 0)
            s[(r[1], r[2])][1] += r[4] - (b[4] if b else 0)
        tot = S[f"{case}-{arm}-r3"]["commits"]
        top = sorted(s.items(), key=lambda x: -x[1][1])[:8]
        print(case, arm, "commits", tot, "wait_stats (event, class): count, total us, us a transaction:")
        for (ev, cl), (n, us) in top:
            print(f"    {ev} [{cl}]: {n:,} waits, {us:,} us, {us / tot:,.1f} us/tx")
        if os.path.exists(d + "/ash.json"):
            ash = json.load(open(d + "/ash.json"))
            n = sum(v for _, v in ash)
            print("    ASH samples", n, "; ".join(f"{k[0]} [{k[1]}, {k[2]}] {v} ({v / max(1, n):.1%})" for k, v in ash[:8]))
