#!/usr/bin/env python3
"""E1 of TMPL-AB-001's close: arms A (opening), B (closing), C (closing, forms off) at C02m, from runs/E1-C02m-<arm>-r<n>/."""
import json, os, sys
B = os.path.expanduser("~/bench-runs/tmpl-ab-001-close"); R = B + "/runs"
TYPES = ("new_order", "payment", "order_status", "delivery", "stock_level")
KEYS = [("CALL", "CALL "), ("item read", "SELECT i_price"), ("stock read", "SELECT s_quantity"), ("wh read", "SELECT w_name"), ("cust read", "SELECT c_discount"),
        ("cust by name", "SELECT c_key FROM oc_customer"), ("stock upd", "UPDATE oc_stock"), ("ol insert", "INSERT INTO oc_order_line"), ("no delete", "DELETE FROM oc_new_order"),
        ("ol deliv upd", "UPDATE oc_order_line"), ("orders upd", "UPDATE oc_orders"), ("stock-level join", "SELECT COUNT(DISTINCT"), ("ol read", "SELECT ol_i_id"), ("no first", "SELECT no_key"), ("COMMIT", "COMMIT"), ("BEGIN", "BEGIN")]
def load(tag):
    d = f"{R}/{tag}"
    if not os.path.exists(d + "/checks.json"): return None
    dr = json.load(open(d + "/driver.json")); cpu = json.load(open(d + "/cpu.json"))["server_cpu_us"]
    tot = sum(v["commits"] for v in dr["tx"].values())
    c = json.load(open(d + "/collect.json"))
    s0 = {r[0]: r for r in (c["engine_start"].get("statement_stats") or [])}
    st = {}
    for r in c["engine_end"]["statement_stats"]:
        b = s0.get(r[0]); calls = r[1] - (b[1] if b else 0); el = r[3] - (b[3] if b else 0); cp = r[8] - (b[8] if b else 0)
        for name, pre in KEYS:
            if r[0].startswith(pre):
                o = st.setdefault(name, [0, 0, 0]); o[0] += calls; o[1] += el; o[2] += cp
    return {"nopm": dr["throughput"]["nopm"], "tps": tot / dr["measure_s"], "cpu_tx": cpu / tot, "cores": cpu / 1e6 / dr["measure_s"], "aborts": sum(dr["aborts"].values()),
            "failed": dr["failed"], "checks": all(x["ok"] for x in json.load(open(d + "/checks.json"))), "tx": dr["tx"], "st": st,
            "load1": json.load(open(d + "/host.json"))["loadavg"][0], "window": bool(s0)}
print("| rep (order) | arm | NOPM | tps (all commits) | server CPU a transaction | server cores busy | aborts | failed | checks | load1 before |"); print("|---|---|---|---|---|---|---|---|---|---|")
S = {}
for rep in (1, 2):
    order = "ABC" if rep % 2 else "CBA"
    for arm in order:
        r = load(f"E1-C02m-{arm}-r{rep}")
        if not r: print("INCOMPLETE", arm, rep); continue
        S[(arm, rep)] = r
        print(f"| {rep} ({order}{', ASH' if rep == 2 else ''}) | {arm} | {r['nopm']:,.0f} NOPM | {r['tps']:,.0f} tps | {r['cpu_tx']:,.0f} us | {r['cores']:.2f} cores | {r['aborts']} aborts | {r['failed']} failed | {'pass' if r['checks'] else 'FAIL'} | {r['load1']:.2f} |")
print(); print("| type | pct | A r1 / r2 | B r1 / r2 | C r1 / r2 |"); print("|---|---|---|---|---|")
def lat(arm, rep, t, p):
    r = S.get((arm, rep)); 
    if not r: return "-"
    return f"{r['tx'][t][p + '_ms']:.3f} ms"
for t in TYPES:
    for p in ("p50", "p99"):
        print(f"| {t} | {p} | " + " | ".join(f"{lat(a, 1, t, p)} / {lat(a, 2, t, p)}" for a in "ABC") + " |")
print(); print("| statement | rep | A CPU a call | B CPU a call | C CPU a call | B/A | C/A | A elapsed a call | B | C | calls A, B, C |"); print("|---|---|---|---|---|---|---|---|---|---|---|")
for name, _ in KEYS:
    for rep in (1, 2):
        v = [S.get((a, rep), {}).get("st", {}).get(name) for a in "ABC"]
        if not all(x and x[0] for x in v): continue
        c = [x[2] / x[0] for x in v]; e = [x[1] / x[0] for x in v]
        print(f"| {name} | {rep} | {c[0]:.2f} us | {c[1]:.2f} us | {c[2]:.2f} us | {c[1] / c[0]:.3f} | {c[2] / c[0]:.3f} | {e[0]:.1f} us | {e[1]:.1f} us | {e[2]:.1f} us | {v[0][0]}, {v[1][0]}, {v[2][0]} |")
