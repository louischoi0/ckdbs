#!/usr/bin/env python3
"""TXN-AA-003 close: every figure of the results file from one rep dir (the archive harness's rep1/).
Usage: close_read.py <label> <rep dir> <ash dir>; prints JSON. Engine figures are window deltas."""
import json, sys
from pathlib import Path

label, d, ash = sys.argv[1], Path(sys.argv[2]), Path(sys.argv[3])
drv = json.load(open(d / "driver.json")); c = json.load(open(d / "collect.json"))
out = {"label": label, "rep": str(d)}
w = (c["window_ns"][1] - c["window_ns"][0]) / 1e9
out["window_s"] = round(w, 1)
out["nopm"] = drv["throughput"]["nopm"]; out["tpm"] = drv["throughput"]["tpm"]
out["failed"] = drv["failed"]; out["aborts"] = drv["aborts"]; out["intended_rollback"] = drv["intended_rollback"]
out["tx"] = {k: {x: v[x] for x in ("commits", "p50_ms", "p90_ms", "p95_ms", "p99_ms", "p999_ms", "max_ms", "mean_ms", "rt90_limit_ms", "rt90_ok") if x in v} for k, v in drv["tx"].items()}
inp = drv["inputs"]; out["delivery"] = {k: inp.get(k) for k in ("deliveries_run", "deliveries_queued", "delivery_lost_race", "delivery_race_exhausted", "districts_skipped")}
out["delivery"]["run_over_queued"] = round(inp["deliveries_run"] / inp["deliveries_queued"], 4) if inp.get("deliveries_queued") else None
s = drv["series"]; n = len(s["tps_1s"]); bins = []
for i in range(0, n, 60):
    j = min(n, i + 60)
    run = sum(s["delivery_1s"][i:j]); q = sum(s["delivery_queue_1s"][i:j])
    calls = sum(s["oldest_calls_1s"][i:j]); us = sum(s["oldest_us_1s"][i:j])
    bins.append({"sec": f"{i}-{j}", "tps": round(sum(s["tps_1s"][i:j]) / (j - i)), "delivery_run": run, "queue_max": max(s["delivery_queue_1s"][i:j]),
                 "oldest_calls": calls, "oldest_us_per_call": round(us / calls, 1) if calls else None})
out["series_by_60s"] = bins
out["checks"] = [(x["name"], x["ok"], x["detail"]) for x in json.load(open(d / "checks.json"))] if (d / "checks.json").exists() else None
ms = {f: v for _, f, v in c["engine_start"]["meta"]}; me = {f: v for _, f, v in c["engine_end"]["meta"]}
out["meta_retire"] = {k: (ms.get(k), me.get(k)) for k in sorted(me) if k.startswith("retire_") or k in ("pages_allocated", "pages_freed")}
rs = {r[1]: r for r in c["engine_start"]["relation_stats"]}; re_ = {r[1]: r for r in c["engine_end"]["relation_stats"]}
cols = ["oid", "name", "deletes", "purged", "lock_waits", "lock_wait_us", "lock_deadlocks", "est_delete_marked", "leaves", "leaf_divisions"]
out["oc_new_order"] = {"start": dict(zip(cols, rs["oc_new_order"])), "end": dict(zip(cols, re_["oc_new_order"]))}
out["relation_leaves_end"] = {k: v[8] for k, v in re_.items() if k.startswith("oc_")}
pa = next(iter(c["os_start"]["procs"].values())); pb = next(iter(c["os_end"]["procs"].values()))
cpu = (pb["oncpu_ns"] - pa["oncpu_ns"]) / 1e9; txs = sum(v["commits"] for v in drv["tx"].values())
out["server_cpu"] = {"core_s": round(cpu, 1), "cores": round(cpu / w, 2), "us_per_tx": round(cpu * 1e6 / txs, 1), "runq_s": round((pb["runq_ns"] - pa["runq_ns"]) / 1e9, 1)}
da, db = c["os_start"]["disk"], c["os_end"]["disk"]
out["device"] = {"write_GB": round((db["write_sectors"] - da["write_sectors"]) * 512 / 1e9, 2), "util_pct": round(100 * (db["io_ms"] - da["io_ms"]) / 1000 / w, 1)}
out["txs_total"] = txs
def _n(x):
    try: return float(x)
    except (TypeError, ValueError): return None
keys = [k for k in sorted(me) if ("window" in k or "horizon" in k or k in ("undo_pages_recycled",))]
out["meta_window"] = {k: (_n(me.get(k)) - _n(ms.get(k))) if _n(me.get(k)) is not None and _n(ms.get(k)) is not None else (ms.get(k), me.get(k)) for k in keys}
mw = out["meta_window"]
r, sk, pn = mw.get("contention_horizon_reclaims"), mw.get("contention_horizon_reclaims_skipped"), mw.get("contention_horizon_reclaims_pinned")
if isinstance(r, float) and isinstance(sk, float) and r + sk:
    out["H1_skipped_share"] = round(sk / (r + sk), 4)
    out["H1a_pinned_share"] = round(pn / r, 4) if r else None
for k in ("contention_window_waits", "contention_window_wait_us"):
    if isinstance(mw.get(k), float): out[k + "_per_tx"] = round(mw[k] / txs, 4)
try:
    a = json.load(open(ash / "ash_summary.json")); out["ash"] = {"samples": a.get("samples"), "rows_total": a.get("rows_total"), "read_after_mark_s": a.get("read_after_mark_s"), "by": a.get("by_state_event_class_kind")}
except Exception as e:
    out["ash"] = str(e)
print(json.dumps(out, indent=1))
