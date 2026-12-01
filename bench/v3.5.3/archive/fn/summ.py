#!/usr/bin/env python3
"""summ.py <run-root> [--json out.json]: the cells of one FN stage as markdown tables.

Reads what cell.sh keeps: each cell's eqbench JSON (the `mix` phase), its
`samples.jsonl` (KDS's core-0 WAL counters, 1 Hz) and its two per-thread CPU
snapshots. Times are milliseconds unless a column says otherwise.
"""
import glob, json, os, sys

root = sys.argv[1]
cells = []
for d in sorted(glob.glob(root + "/*/")):
    tag = os.path.basename(d.rstrip("/"))
    c = {"tag": tag, "rc": open(d + "rc").read().strip() if os.path.exists(d + "rc") else "no rc"}
    cells.append(c)
    if os.path.exists(d + "stopcheck"):
        c["stopcheck"] = open(d + "stopcheck").read().strip()
    try:
        o = json.load(open(d + "out.json"))
    except Exception:
        continue
    m = next((p for p in o["phases"] if p["name"] == "mix"), None)
    if m is None or not m["latency"]["ops"]:
        c["rc"] += " (no mix phase or no operation in it)"
        continue
    ops = m["latency"]["ops"]
    c.update(engine=o["engine"], tps=m["throughput_ops"], ops=ops, lat=m["latency"], kinds=m["kinds"],
             cpu=m["server_cpu_us_per_op"], client_cpu=m["client_cpu_us_per_op"],
             breakdown={k: v for k, v in m["breakdown"].items() if v is not None},
             events=sorted(({"name": e["name"], "class": e["class"], "us_per_op": e["total_us"] / ops, "count": e["count"]}
                            for e in m["events"] if e["total_us"] > 0), key=lambda e: -e["us_per_op"]),
             failed=o["meta"]["mix"]["transactions_failed"], load_s=o["meta"]["load_seconds"],
             checks=sum(1 for k in o["checks"] if k["ok"]), nchecks=len(o["checks"]), wall=m["wall_s"],
             terminals=m["terminals"], warehouses=o["meta"]["scale"]["warehouses"])
    # KDS's WAL counters over the mix, less 2 s at each end.
    try:
        t_mix = int(open(d + "status.cell").read().split()[0])  # unix seconds, the mix's start
        S = [json.loads(l) for l in open(d + "samples.jsonl")]
        w = [s for s in S if "err" not in s and t_mix + 2 <= s["t"] <= t_mix + m["wall_s"] - 2]
        a, b = w[0], w[-1]
        dt = b["t"] - a["t"]
        sy = b["wal_syncs"] - a["wal_syncs"]
        c["wal"] = {"syncs_per_s": sy / dt, "tx_per_sync": c["tps"] * dt / sy if sy else None,
                    "synced_per_sync": (b["wal_sync_synced"] - a["wal_sync_synced"]) / sy if sy else None,
                    "flush_wait_mean_us": (b["cwf_us"] - a["cwf_us"]) / max(1, b["cwf_n"] - a["cwf_n"]) if "cwf_n" in a else None,
                    "samples": len(w)}
    except Exception:
        pass
for c in cells:
    d = f"{root}/{c['tag']}/"
    try:
        a, b = json.load(open(d + "threads.a.json")), json.load(open(d + "threads.b.json"))
        dt, hz, by = b["t"] - a["t"], a["hz"], {}
        for tid, t in b["threads"].items():
            p = a["threads"].get(tid, {"utime": 0, "stime": 0})
            e = by.setdefault(t["name"], [0, 0.0, 0.0])
            e[0] += 1
            e[1] += (t["utime"] - p["utime"]) / hz / dt * 100
            e[2] += (t["stime"] - p["stime"]) / hz / dt * 100
        c["threads"] = {"seconds": dt, "by_name": by, "user_pct": sum(e[1] for e in by.values()),
                        "sys_pct": sum(e[2] for e in by.values())}
    except Exception:
        pass

ms_ = lambda us: f"{us / 1000:.2f}"
print("| cell | engine | tps | load s | p0 | p25 | p50 | p95 | p99 | max | server CPU µs/op | failed | checks | rc |")
print("|---|---|---|---|---|---|---|---|---|---|---|---|---|---|")
for c in cells:
    if "tps" not in c:
        print(f"| {c['tag']} | - | no result | | | | | | | | | | | {c['rc']} |")
        continue
    L = c["lat"]
    print(f"| {c['tag']} | {c['engine']} | {c['tps']:.0f} | {c['load_s']:.1f} | {ms_(L['p0_us'])} | {ms_(L['p25_us'])} | {ms_(L['p50_us'])} | "
          f"{ms_(L['p95_us'])} | {ms_(L['p99_us'])} | {ms_(L['max_us'])} | {c['cpu']:.0f} | {c['failed']} | {c['checks']}/{c['nchecks']} | {c['rc']} |")
print("\n| cell | kind | ops | p0 | p25 | p50 | p95 | p99 | max |\n|---|---|---|---|---|---|---|---|---|")
for c in cells:
    for k, v in sorted(c.get("kinds", {}).items()):
        print(f"| {c['tag']} | {k} | {v['ops']} | {ms_(v['p0_us'])} | {ms_(v['p25_us'])} | {ms_(v['p50_us'])} | {ms_(v['p95_us'])} | {ms_(v['p99_us'])} | {ms_(v['max_us'])} |")
print("\n| cell | breakdown, µs/op (the engine's own accounting) | waits, µs/op (largest first) | WAL: syncs/s, tx/sync, flush wait mean µs |\n|---|---|---|---|")
for c in cells:
    if "tps" not in c:
        continue
    bd = ", ".join(f"{k} {v:.0f}" for k, v in sorted(c["breakdown"].items(), key=lambda x: -x[1]) if v >= 0.5) or "-"
    ev = ", ".join(f"{e['name']} {e['us_per_op']:.0f}" for e in c["events"][:5]) or "-"
    w = c.get("wal")
    wal = "-" if not w or w["tx_per_sync"] is None else f"{w['syncs_per_s']:.0f}, {w['tx_per_sync']:.2f}, {w['flush_wait_mean_us'] or 0:.0f}"
    print(f"| {c['tag']} | {bd} | {ev} | {wal} |")
if any("threads" in c for c in cells):
    print("\n| cell | window s | user % of one CPU | system % | by thread name: count, user %, system % |\n|---|---|---|---|---|")
    for c in cells:
        t = c.get("threads")
        if t:
            by = "; ".join(f"{n} x{e[0]}: {e[1]:.0f}, {e[2]:.0f}" for n, e in sorted(t["by_name"].items(), key=lambda x: -(x[1][1] + x[1][2])) if e[1] + e[2] >= 0.5)
            print(f"| {c['tag']} | {t['seconds']:.0f} | {t['user_pct']:.0f} | {t['sys_pct']:.0f} | {by} |")
for c in cells:
    if "stopcheck" in c and "server_alive_at_return=yes stop_lines_before_kill=0" not in c["stopcheck"]:
        print(f"\nSTOP CHECK {c['tag']}: {c['stopcheck']}")
if "--json" in sys.argv:
    json.dump(cells, open(sys.argv[sys.argv.index("--json") + 1], "w"), indent=1)
