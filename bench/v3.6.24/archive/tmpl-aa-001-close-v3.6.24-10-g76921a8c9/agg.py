#!/usr/bin/env python3
import json, glob, os, statistics as st
R = os.path.expanduser("~/bench-runs/tmpl-aa-001-close/runs")
rows = {}
for d in sorted(glob.glob(R + "/C0*-*-r*")):
    tag = os.path.basename(d)
    case, arm, rep = tag.split("-")
    if not os.path.exists(d + "/driver.json") or not os.path.exists(d + "/cpu.json"):
        continue
    dr = json.load(open(d + "/driver.json"))
    cpu = json.load(open(d + "/cpu.json"))["server_cpu_us"]
    tx = dr["tx"]
    tot = sum(v["commits"] for v in tx.values())
    secs = dr["measure_s"]
    r = {"case": case, "arm": arm, "rep": rep, "nopm": dr["throughput"]["nopm"], "tpm": dr["throughput"]["tpm"], "commits": tot,
         "tps": tot / secs, "cpu_tx": cpu / tot, "cpu_cores": cpu / 1e6 / secs, "failed": dr["failed"], "aborts": dr["aborts"],
         "tx": tx, "checks": all(c["ok"] for c in json.load(open(d + "/checks.json")))}
    rows[tag] = r
json.dump(rows, open(os.path.dirname(R) + "/summary.json", "w"), indent=1)
for case in ("C01", "C02"):
    for arm in "AB":
        rs = [r for r in rows.values() if r["case"] == case and r["arm"] == arm]
        print(case, arm, "n=%d" % len(rs), "nopm", [round(r["nopm"]) for r in rs], "tps", [round(r["tps"]) for r in rs],
              "cpu/tx", [round(r["cpu_tx"]) for r in rs], "failed", [r["failed"] for r in rs], "checks", [r["checks"] for r in rs])
        for t in ("new_order", "payment", "delivery", "order_status", "stock_level"):
            print("   ", t, "p50", [r["tx"][t]["p50_ms"] for r in rs], "p99", [r["tx"][t]["p99_ms"] for r in rs])
