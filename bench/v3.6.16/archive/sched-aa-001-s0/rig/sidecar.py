#!/usr/bin/env python3
"""SCHED-AA-001-S0: reads the server's views at the driver's two marks, while the harness's server runs.
At marks/measure_start and marks/measure_end: sys.meta (the spike's section `sched_aa_spike` among it),
sys.run_queue_waits, sys.run_queue_histogram, sys.commit_wait_spans, sys.wait_stats. At measure_end also sys.ash
(the last run's waits, bench/README.md) and sys.lock_waits.
Usage: sidecar.py <runs dir> <started-after epoch> <port> <measure s> <out dir>"""
import json, subprocess, sys, time
from pathlib import Path

OLTPC = Path.home() / "workspaces/db-perf-archive/harness/oltpc/target/release/oltpc"
runs, t0, port, measure, out = Path(sys.argv[1]), float(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), Path(sys.argv[5])
out.mkdir(parents=True, exist_ok=True)
conn = f"127.0.0.1:{port}:2"
BOTH = {
    "meta": "SELECT section, field, value FROM sys.meta",
    "run_queue_waits": "SELECT * FROM sys.run_queue_waits",
    "run_queue_histogram": "SELECT * FROM sys.run_queue_histogram",
    "commit_wait_spans": "SELECT core, span, count, total_us, max_us FROM sys.commit_wait_spans",
    "wait_stats": "SELECT core, event, class, count, total_us, max_us FROM sys.wait_stats",
}
END = {
    "ash": "SELECT sample_ts_us, core, session_kind, state, event, class FROM sys.ash",
    "lock_waits": "SELECT seq, core, waited_us, unit, mode, outcome, rel_oid FROM sys.lock_waits",
}


def sql(q):
    r = subprocess.run([str(OLTPC), "sql", "--engine", "kds", "--conn", conn, "--q", q], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout, r.stderr


def wait_mark(name, deadline):
    while time.time() < deadline:
        for d in runs.iterdir():
            if d.is_dir() and d.stat().st_mtime >= t0:
                for m in d.glob(f"*/rep1/marks/{name}"):
                    if m.stat().st_mtime >= t0:
                        return m
        time.sleep(0.25)
    return None


def read(tag, views):
    got = {}
    for name, q in views.items():
        rc, o, e = sql(q)
        (out / f"{tag}_{name}.txt").write_text(o)
        got[name] = {"rc": rc, "rows": sum(1 for l in o.splitlines() if l.startswith("[")), "stderr": e[-300:]}
    return got


summary = {}
m = wait_mark("measure_start", time.time() + 3600)
if m is None:
    sys.exit("no measure_start mark")
t = time.time()
summary["start"] = {"mark": str(m), "views": read("start", BOTH), "read_s": round(time.time() - t, 2)}
m = wait_mark("measure_end", time.time() + 3600)
if m is None:
    sys.exit("no measure_end mark")
t = time.time()
summary["end"] = {"mark": str(m), "views": read("end", {**BOTH, **END}), "read_s": round(time.time() - t, 2)}
rows = [json.loads(l) for l in (out / "end_ash.txt").read_text().splitlines() if l.startswith("[")]
if rows:
    hi = max(r[0] for r in rows)
    win = [r for r in rows if r[0] >= hi - measure * 1_000_000]
    agg = {}
    for r in win:
        k = f"{r[3]}|{r[4]}|{r[5]}|{r[2]}"
        agg[k] = agg.get(k, 0) + 1
    summary["ash"] = {"window_rule": f"samples with sample_ts_us >= max - {measure} s", "rows_total": len(rows), "samples": len(win),
                      "by_state_event_class_kind": dict(sorted(agg.items(), key=lambda x: -x[1]))}
(out / "sidecar_summary.json").write_text(json.dumps(summary, indent=1))
print(json.dumps({"start_rows": {k: v["rows"] for k, v in summary["start"]["views"].items()},
                  "end_rows": {k: v["rows"] for k, v in summary["end"]["views"].items()}}))
