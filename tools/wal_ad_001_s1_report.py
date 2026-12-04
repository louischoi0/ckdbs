#!/usr/bin/env python3
"""Tables for WAL-AD-001-S1's results file from `wal_ad_001_s1.py`'s runs.jsonl.

    wal_ad_001_s1_report.py RUNS.jsonl
"""
import json, sys


def row(r):
    d = r["d"]["meta"]
    w = r["mix"]["wall_s"]
    c = d.get("commits", 0)
    lat = r["mix"].get("latency", {})
    wf = r["d"]["waits"].get("commit.wal_flush", {"count": 0, "total_us": 0})
    by = {}
    for k, n in r["d"]["ash"].items():
        ev = k.split("|")[2]
        by[ev] = by.get(ev, 0) + n
    rec = r["recovery"]
    # `commits` counts a wrote-nothing end (order status, stock level), which writes no
    # commit record and so is no recovery winner: the writing kinds' share of the mix.
    k = {n: v["ops"] for n, v in r["mix"]["kinds"].items()}
    writing = (k["new-order"] + k["payment"] + k["delivery"]) / (
        k["new-order"] + k["payment"] + k["delivery"] + k["order-status"] + k["stock-level"])
    return {
        "cell": r["cell"], "iv": r["interval_ms"], "i": r["i"],
        "tps": c / w, "log_c": d.get("wal_append_lsn", 0) / c, "img_c": d.get("one_pool_fetch_image_bytes", 0) / c,
        "imgs": d.get("one_pool_fetch_images", 0), "runs": d.get("one_checkpoint_runs", 0),
        "cpu_us_c": 1e6 * r["server_cpu_s"] / c if r["server_cpu_s"] else None,
        "wf_mean": wf["total_us"] / wf["count"] if wf["count"] else 0, "wf_n": wf["count"],
        "lat": {k: lat.get(k + "_us") for k in ("p0", "p25", "p50", "p95", "p99", "max")},
        # FD-S1's estimate of the replay range: the commits the mount replayed over the
        # mix's rate of writing commits.
        "writing": writing,
        "replay_s": (rec.get("recovery_committed") or 0) / (writing * c / w) if c else None,
        "rec_committed": rec.get("recovery_committed"), "rec_records": rec.get("recovery_records"), "redo_applied": rec.get("recovery_redo_applied"),
        "analysis_us": rec.get("recovery_analysis_us"), "redo_us": rec.get("recovery_redo_us"),
        "ckpt_us": rec.get("recovery_checkpoint_us"), "mount_s": r["mount_s"],
        "wal_kill": r["wal_dir_bytes_at_kill"], "wal_files": r["wal_files_at_kill"],
        "census": r["census_equal"], "checks": all(x.get("ok") for x in (r.get("checks") or [{"ok": False}])),
        "eq_rc": r["eq_rc"], "gate": [t["syncs"] for t in r["gate"]["tries"]], "gate_ok": r["gate"]["passed"],
        "roll_waits": d.get("wal_roll_blocked_waits", 0), "ash": by, "t": r["t"], "load": r["load"],
        "builders": r["builders"], "wall": w,
    }


def main():
    rows = [row(json.loads(x)) for x in open(sys.argv[1])]
    for r in rows:
        print(json.dumps(r, default=lambda v: round(v, 1) if isinstance(v, float) else v))


if __name__ == "__main__":
    main()
