import json, glob, os
base = os.path.expanduser("~/bench-runs/core-scaling/sync/runs/")
for d in sorted(glob.glob(base + "*")):
    try: o = json.load(open(d + "/out.json"))
    except Exception: continue
    m = [p for p in o["phases"] if p["name"] == "mix"][0]
    if d.endswith("gA4"): print(sorted(m.keys()))
    ev = {e["name"]: (e["count"], e["total_us"]) for e in m["events"] if e["total_us"] > 0}
    top = sorted(ev.items(), key=lambda x: -x[1][1])[:4]
    ch = [c["ok"] for c in o["checks"]].count(True)
    print(os.path.basename(d), round(m["throughput_ops"]), {k: m[k] for k in m if k.startswith(("p0", "p25", "p50", "p95", "p99", "ops", "server_cpu", "latency"))},
          {k: round(v or 0) for k, v in m["breakdown"].items() if k in ("commit", "lock", "execution")},
          "failed", o["meta"]["mix"]["transactions_failed"], "checks", ch, top)
