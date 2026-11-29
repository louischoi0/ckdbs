import json, os
R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "runs")
MAP = {"s0": ["trade-insert", "account-update"],
       "s1": ["read-bar-lookup", "read-join-point", "read-bar-range", "qps-bar-lookup-warm", "qps-point-join-warm"],
       "s3": ["pk-user", "loans-by-user", "join-loan-user"], "s4": ["pk[declared]", "tape200[declared]"]}
print("| cell | phase | ops | p0 | p25 | p50 | p95 | p99 |\n|---|---|---|---|---|---|---|---|")
for t in ("c1", "c4"):
    for s, ph in MAP.items():
        d = json.load(open(f"{R}/{s}_{t}/out.json"))
        for p in d["phases"]:
            if p["name"] in ph:
                l = p["latency"]
                print(f"| {s}_{t} | {p['name']} | {l['ops']} | {l['p0_us']:.1f} | {l['p25_us']:.1f} | {l['p50_us']:.1f} | {l['p95_us']:.1f} | {l['p99_us']:.1f} |")
