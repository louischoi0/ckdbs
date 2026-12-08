import json, glob, os, statistics as st, collections
B = os.path.expanduser("~/bench-runs/tmpl-aa-001-close")
R = B + "/runs"
S = json.load(open(B + "/summary.json"))
print("== medians of 3: tx commits p50 p90 p95 p99 p999 max")
for case in ("C01", "C02"):
    for arm in "AB":
        for t in ("new_order", "payment", "delivery", "order_status", "stock_level"):
            rs = [S[f"{case}-{arm}-r{i}"]["tx"][t] for i in (1, 2, 3)]
            print(case, arm, t, "commits", int(st.median(r["commits"] for r in rs)),
                  *[f"{k}={st.median(r[k] for r in rs):.3f}" for k in ("p50_ms", "p90_ms", "p95_ms", "p99_ms", "p999_ms", "max_ms")])
print("== templates counters and waits")
for case in ("C01", "C02"):
    for arm in "AB":
        for i in (1, 2, 3):
            d = json.load(open(f"{R}/{case}-{arm}-r{i}/driver.json"))
            print(case, arm, i, d["templates"]["counts"], "failed", d["failed"], "rollback", d["intended_rollback"])
        c = json.load(open(f"{R}/{case}-{arm}-r3/collect.json"))
        s = collections.defaultdict(lambda: [0, 0])
        e = {(r[0], r[1]): r for r in c["engine_start"]["wait_stats"]}
        for r in c["engine_end"]["wait_stats"]:
            b = e.get((r[0], r[1]))
            s[r[1]][0] += r[3] - (b[3] if b else 0)
            s[r[1]][1] += r[4] - (b[4] if b else 0)
        print(case, arm, "wait_stats delta (count,total_ms):", {k: (v[0], round(v[1] / 1000)) for k, v in sorted(s.items(), key=lambda x: -x[1][1])[:8]})
