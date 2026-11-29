#!/usr/bin/env python3
"""analyze.py <runs-dir> <tag>...: per-cell tables for the PG core-scaling file."""
import sys, json, collections, os
runs = sys.argv[1]
KINDS = ["new-order", "payment", "order-status", "delivery", "stock-level", "new-order-rollback"]
out = {}
for tag in sys.argv[2:]:
    d = f"{runs}/{tag}"
    j = json.load(open(f"{d}/out.json"))
    term = j["options"]["terminals"]
    m = [p for p in j["phases"] if p["name"] == "mix"][0]
    L = m["latency"]
    r = {"tag": tag, "terminals": int(term), "tps": m["throughput_ops"], "ops": L["ops"],
         "tpm_no": j["meta"]["mix"]["new_orders_per_minute"], "failed": j["meta"]["mix"]["transactions_failed"],
         "rollbacks": j["meta"]["mix"]["new_order_business_rollbacks"],
         "lat": {k: L[k] for k in ("p0_us", "p25_us", "p50_us", "p95_us", "p99_us", "mean_us")},
         "srv_cpu_us": m["server_cpu_us_per_op"], "cli_cpu_us": m["client_cpu_us_per_op"],
         "errors": m["errors"], "checks": [(c["name"], c["ok"]) for c in j["checks"]],
         "kinds": m["kinds"], "load_s": j["meta"]["load_seconds"], "ended": j["ended_unix"]}
    r["cores_used"] = r["srv_cpu_us"] * r["tps"] / 1e6 if r["srv_cpu_us"] else None
    # wait samples
    rows = collections.defaultdict(list)  # ts -> [(btype,state,type,event,n)]
    for line in open(f"{d}/waits.txt"):
        p = line.rstrip("\n").split("|")
        if len(p) != 6:
            continue
        rows[float(p[0])].append((p[1], p[2], p[3], p[4], int(p[5])))
    # end of mix: last sample with >= terminals+1 client sessions
    ts = sorted(rows)
    end = None
    for t in ts:
        n = sum(x[4] for x in rows[t] if x[0] == "client backend")
        if n >= r["terminals"] + 1:
            end = t
    start = end - 40.0
    win = [t for t in ts if start <= t <= end]
    tot = collections.Counter()
    sess = 0
    for t in win:
        for (bt, st, ty, ev, n) in rows[t]:
            if bt != "client backend":
                continue
            sess += n
            if st == "active":
                tot[("active", ty or "CPU", ev or "CPU")] += n
            elif st == "idle in transaction":
                tot[("idle in transaction", "", "")] += n
            else:
                tot[("idle", "", "")] += n
    r["nsamples"] = len(win)
    r["sess_samples"] = sess
    r["split"] = {"/".join(k): v / sess for k, v in tot.items()}
    # counters
    c = []
    for line in open(f"{d}/counters.txt"):
        p = line.strip().split("|")
        if len(p) == 7:
            c.append([float(x) for x in p])
    def at(t):
        return min(c, key=lambda x: abs(x[0] - t))
    a, b = at(start), at(end)
    dt = b[0] - a[0]
    r["fsyncs_s"] = (b[2] - a[2]) / dt
    r["wal_writes_s"] = (b[1] - a[1]) / dt
    r["commits_s"] = (b[3] - a[3]) / dt
    r["rollbacks_s"] = (b[4] - a[4]) / dt
    r["deadlocks"] = b[5] - a[5]
    r["wal_mb_s"] = (b[6] - a[6]) / dt / 1e6
    out[tag] = r
json.dump(out, open(f"{runs}/analysis.json", "w"), indent=1, default=str)
for tag, r in out.items():
    print(f"== {tag} terminals={r['terminals']} tps={r['tps']:.0f} tpmNO={r['tpm_no']:.0f} ops={r['ops']} failed={r['failed']} rollbacks={r['rollbacks']} errors={r['errors']}")
    print("  lat", {k: round(v) for k, v in r["lat"].items()}, "cores_used", r["cores_used"] and round(r["cores_used"], 2), "srv_us/op", r["srv_cpu_us"] and round(r["srv_cpu_us"]), "cli_us/op", round(r["cli_cpu_us"]))
    print("  checks", all(ok for _, ok in r["checks"]), [n for n, ok in r["checks"] if not ok], "load_s", round(r["load_s"], 1))
    print(f"  win samples={r['nsamples']} fsync/s={r['fsyncs_s']:.0f} walwrites/s={r['wal_writes_s']:.0f} commits/s={r['commits_s']:.0f} commits/fsync={r['commits_s']/max(r['fsyncs_s'],1e-9):.2f} deadlocks={r['deadlocks']} walMB/s={r['wal_mb_s']:.1f}")
    for k, v in sorted(r["split"].items(), key=lambda kv: -kv[1])[:12]:
        print(f"    {v*100:6.2f}%  {k}")
    for k in KINDS:
        if k in r["kinds"]:
            x = r["kinds"][k]
            print(f"  kind {k}: ops={x['ops']} mean={x['mean_us']:.0f} p50={x['p50_us']:.0f} p95={x['p95_us']:.0f} p99={x['p99_us']:.0f}")
