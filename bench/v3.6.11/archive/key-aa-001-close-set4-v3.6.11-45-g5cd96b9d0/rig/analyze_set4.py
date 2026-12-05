#!/usr/bin/env python3
"""KEY-AA-001-S6: set 4 with the 100 ms reps of sets 1 and 2, read from each rep's driver.json, collect.json and host_load.json, the last runs'
sys.ash reads and H6's h6.json. Usage: analyze_ab.py <D> ; reads <D>/log/ab.runs (label, run dir). Prints text and
writes <D>/run/ab.summary.json."""
import collections, glob, json, os, sys

D = sys.argv[1]
CASE = "DBC-C02-ICR-KDS-0013"
TYPES = ("new_order", "payment", "order_status", "delivery", "stock_level")
out = {"reps": {}}
# sys.ash stamps a sample with the instance's monotonic clock; the driver's window is in unix time. The host's
# unix-less-monotonic offset, read with clock_gettime at the analysis (2026-12-04 18:56 UTC; CLOCK_BOOTTIME reads the same):
MONO_OFF_US = int(1796048078.1752 * 1e6)


def rep_dir(run):
    for n in ("rep1", "rep1-discard1"):
        if os.path.exists(f"{run}/{CASE}/{n}/driver.json"):
            return f"{run}/{CASE}/{n}"
    return None


for line in open(f"{D}/log/ab4all.runs"):
    label, run = line.split()
    d = rep_dir(run)
    if not d:
        print(f"== {label}: no driver.json under {run}")
        out["reps"][label] = {"run": run, "missing": True}
        continue
    dr = json.load(open(f"{d}/driver.json")); c = json.load(open(f"{d}/collect.json")); h = json.load(open(f"{d}/host_load.json"))
    chk = json.load(open(f"{d}/checks.json")) if os.path.exists(f"{d}/checks.json") else None
    tx, inp, s = dr["tx"], dr["inputs"], dr["series"]
    secs = (dr["window"]["end_unix_ns"] - dr["window"]["start_unix_ns"]) / 1e9
    commits = sum(tx[t]["commits"] for t in TYPES)
    r = {"run": run, "dir": d, "discarded": d.endswith("discard1"), "window_s": round(secs), "nopm": dr["throughput"]["nopm"], "tpm": dr["throughput"]["tpm"],
         "commits": commits, "tps": round(commits / secs, 1), "failed": dr["failed"], "aborts": dr["aborts"],
         "tx": {t: {k: tx[t][k] for k in ("commits", "p50_ms", "p90_ms", "p95_ms", "p99_ms", "p999_ms", "max_ms", "mean_ms")} for t in TYPES},
         "delivery": {"queued": inp["deliveries_queued"], "completed": tx["delivery"]["commits"], "ratio": round(tx["delivery"]["commits"] / inp["deliveries_queued"], 3),
                      "queue_end": s["delivery_queue_1s"][-1], "lost_race_a_delivery": round(inp["delivery_lost_race"] / max(tx["delivery"]["commits"], 1), 2),
                      "districts_skipped": inp["districts_skipped"],
                      "per_30s": [round(sum(s["delivery_1s"][i:i + 30]) / 30, 1) for i in range(0, len(s["delivery_1s"]), 30)],
                      "queue_per_30s": [s["delivery_queue_1s"][min(i + 29, len(s["delivery_queue_1s"]) - 1)] for i in range(0, len(s["delivery_queue_1s"]), 30)]},
         "oldest_read_mean_ms_per_30s": [round(sum(s["oldest_us_1s"][i:i + 30]) / max(sum(s["oldest_calls_1s"][i:i + 30]), 1) / 1000, 3) for i in range(0, len(s["oldest_us_1s"]), 30)],
         "guard": h.get("guard"), "loadavg": h.get("loadavg"), "competing": h.get("competing"), "quiet_wait_s": h.get("quiet_wait_s"),
         "checks": chk if not isinstance(chk, dict) else {k: chk[k] for k in list(chk)[:8]}}
    # oc_new_order, sys.relation_stats: oid, name, deletes, purged, lock_waits, lock_wait_us, lock_deadlocks, est_delete_marked, leaves, leaf_divisions
    rs0 = {x[1]: x for x in c["engine_start"]["relation_stats"]}; rs1 = {x[1]: x for x in c["engine_end"]["relation_stats"]}
    a, b = rs0["oc_new_order"], rs1["oc_new_order"]
    r["oc_new_order"] = {"deletes": b[2] - a[2], "purged": b[3] - a[3], "delete_marked_start": a[2] - a[3], "delete_marked_end": b[2] - b[3],
                         "est_delete_marked_start": a[7], "est_delete_marked_end": b[7], "leaves_start": a[8], "leaves_end": b[8], "lock_waits": b[4] - a[4], "lock_wait_s": round((b[5] - a[5]) / 1e6, 1)}
    # waits: sys.wait_stats (core, event, class, count, total_us, max_us), end less start, summed over cores
    w0 = collections.Counter(); w1 = collections.Counter(); n0 = collections.Counter(); n1 = collections.Counter()
    for x in c["engine_start"]["wait_stats"]:
        if x[0] is not None:  # the NULL-core rows are the sums over cores
            w0[(x[2], x[1])] += x[4]; n0[(x[2], x[1])] += x[3]
    for x in c["engine_end"]["wait_stats"]:
        if x[0] is not None:
            w1[(x[2], x[1])] += x[4]; n1[(x[2], x[1])] += x[3]
    ev = {k: (w1[k] - w0[k], n1[k] - n0[k]) for k in w1 if w1[k] - w0[k] or n1[k] - n0[k]}
    cls = collections.Counter()
    for (cl, e), (us, n) in ev.items():
        cls[cl] += us
    r["wait_us_a_txn_by_class"] = {k: round(v / commits, 1) for k, v in cls.most_common()}
    r["wait_top_events"] = [{"class": cl, "event": e, "count": n, "total_s": round(us / 1e6, 2), "us_a_txn": round(us / commits, 1)}
                            for (cl, e), (us, n) in sorted(ev.items(), key=lambda kv: -kv[1][0])[:10]]
    cpu = c["os_end"]["cpu"]["usage_usec"] - c["os_start"]["cpu"]["usage_usec"]
    r["server_cpu_us_a_txn"] = round(cpu / commits, 1); r["server_cpu_cores"] = round(cpu / 1e6 / secs, 2)
    dk0, dk1 = c["os_start"]["disk"], c["os_end"]["disk"]
    fl = dk1["flushes"] - dk0["flushes"]; wr = dk1["writes"] - dk0["writes"]
    r["device"] = {"flushes": fl, "ms_a_flush": round((dk1["flush_ms"] - dk0["flush_ms"]) / max(fl, 1), 3), "writes": wr,
                   "ms_a_write": round((dk1["write_ms"] - dk0["write_ms"]) / max(wr, 1), 3), "write_gib": round((dk1["write_sectors"] - dk0["write_sectors"]) * 512 / 2**30, 2)}
    m1 = {(x[0], x[1]): x[2] for x in c["engine_end"]["meta"]}
    r["retire_meta"] = {k[1]: v for k, v in m1.items() if k[0] == "retire"}
    ashp = f"{D}/run/ash.{label}.jsonl"
    if os.path.exists(ashp) and os.path.getsize(ashp):
        rows = [json.loads(l) for l in open(ashp)]  # sample_ts_us, core, session_kind, state, event, class, late, wait_elapsed_us
        top = max(x[0] for x in rows)
        lo = dr["window"]["start_unix_ns"] // 1000 - MONO_OFF_US; hi = dr["window"]["end_unix_ns"] // 1000 - MONO_OFF_US
        win = [x for x in rows if lo < x[0] <= hi]
        ses = [x for x in win if x[2] == "session"]
        def long(ev, us):
            return [x for x in ses if x[4] == ev and x[7] is not None and x[7] >= us]
        lw = {f"{ev}>={us // 1000}ms": round(100 * len(long(ev, us)) / len(ses), 2) for ev in ("commit.wal_flush", "app.lock_wait") for us in (10000, 20000)}
        pc = collections.Counter(x[1] for x in long("commit.wal_flush", 10000))
        byc = collections.Counter(x[5] for x in win); bye = collections.Counter((x[5], x[4], x[3]) for x in win)
        bycore = collections.defaultdict(collections.Counter)
        for x in win:
            bycore[x[1]][x[5]] += 1
        r["ash"] = {"samples_read": len(rows), "samples_in_window": len(win), "window": "the driver's window, on the monotonic clock", "last_sample_after_window_end_s": round((top - hi) / 1e6, 2), "interval_ms": 100,
                    "long_wait_share_of_session_samples_pct": lw, "commit_10ms_samples_by_core": [pc.get(i, 0) for i in range(8)],
                    "late": sum(1 for x in win if x[6]), "span_s_in_ring": round((top - min(x[0] for x in rows)) / 1e6, 1),
                    "share_by_class": {k: round(100 * v / len(win), 1) for k, v in byc.most_common()},
                    "top_events": [{"class": k[0], "event": k[1], "state": k[2], "samples": v, "share_pct": round(100 * v / len(win), 1)} for k, v in bye.most_common(8)],
                    "by_core_top_class": {str(core): {k: round(100 * v / sum(cn.values()), 1) for k, v in cn.most_common(3)} for core, cn in sorted(bycore.items())},
                    "by_session_kind": dict(collections.Counter(x[2] for x in win))}
        mp = f"{D}/run/meta.{label}.jsonl"
        if os.path.exists(mp):
            mm = [json.loads(l) for l in open(mp)]
            r["ash"]["ash_busy"] = [x for x in mm if "ash" in x[1]]
    out["reps"][label] = r
    print(f"== {label}: {d}{' (DISCARDED by the guard)' if r['discarded'] else ''}")
    print(f"  window {r['window_s']} s; NOPM {r['nopm']:.0f}; tps {r['tps']}; failed {r['failed']}; aborts {r['aborts']}; guard {r['guard']}")
    for t in TYPES:
        x = r["tx"][t]
        print(f"  {t}: commits {x['commits']} p50 {x['p50_ms']:.2f} ms p90 {x['p90_ms']:.2f} ms p99 {x['p99_ms']:.2f} ms")
    print(f"  delivery {r['delivery']}")
    print(f"  oldest read per 30 s ms {r['oldest_read_mean_ms_per_30s']}")
    print(f"  oc_new_order {r['oc_new_order']}; retire {r['retire_meta']}")
    print(f"  waits us/txn by class {r['wait_us_a_txn_by_class']}")
    print(f"  top events {[(e['class'], e['event'], e['us_a_txn']) for e in r['wait_top_events'][:6]]}")
    print(f"  server cpu {r['server_cpu_us_a_txn']} us/txn, {r['server_cpu_cores']} cores; device {r['device']}")
    if "ash" in r:
        print(f"  ash {json.dumps(r['ash'])[:900]}")
for hname in ():
    if not os.path.exists(f"{D}/run/{hname}.json"):
        continue
    h6 = json.load(open(f"{D}/run/{hname}.json"))
    out[hname] = {"blocks": h6["blocks"], "relation_stats": h6.get("relation_stats"), "rows_at_end": h6.get("rows_at_end"),
                 "retire": [m for m in h6.get("meta", []) if m[0] == "retire" or "ash" in m[1]], "conf": h6["conf"], "bin_sha256": h6["bin_sha256"],
                 "client_cpus": h6["client_cpus"], "server_cpus": h6["server_cpus"], "host_before": h6["host_before"]}
    print("==", hname)
    for b in h6["blocks"]:
        w = {k: round(v["total_us"] / b["txns"], 1) for k, v in b["waits"].items()}
        print(f"  {b['arm']}{b['block']}: {b['tps']} tps p0 {b['lat_us']['p0']} p25 {b['lat_us']['p25']} p50 {b['lat_us']['p50']} p90 {b['lat_us']['p90']} p99 {b['lat_us']['p99']} p99.9 {b['lat_us']['p99.9']} max {b['lat_us']['p100']} us; cpu {b['server_cpu_us_a_txn']} us/txn; waits us/txn {w}; ash {b['ash']}; load {b['host']['loadavg'].split()[0]} builds {len(b['host']['builds'])}; spans {b.get('commit_spans')}")
    print("  ", out[hname]["relation_stats"], out[hname]["rows_at_end"], out[hname]["retire"])
json.dump(out, open(f"{D}/run/ab4.summary.json", "w"), indent=1)
