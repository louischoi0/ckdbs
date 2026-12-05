#!/usr/bin/env python3
"""BTREE-AB-001 close R5 (rig of WAL-AD-002-S1, window 600 s; also reads sys.settings and sys.meta): read sys.ash (and sys.checkpoints) the moment the driver writes marks/measure_end, while the
harness's server still runs (it stops the server after the collector and the checks). Usage:
ash_sidecar.py <runs dir> <started-after epoch> <port> <measure s> <out dir>"""
import json, subprocess, sys, time
from pathlib import Path

OLTPC = Path.home() / "workspaces/db-perf-archive/harness/oltpc/target/release/oltpc"
runs, t0, port, measure, out = Path(sys.argv[1]), float(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]), Path(sys.argv[5])
out.mkdir(parents=True, exist_ok=True)
conn = f"127.0.0.1:{port}:2"


def sql(q):
    r = subprocess.run([str(OLTPC), "sql", "--engine", "kds", "--conn", conn, "--q", q], capture_output=True, text=True, timeout=120)
    return r.returncode, r.stdout, r.stderr


deadline = time.time() + 3600
mark = None
while time.time() < deadline and mark is None:
    for d in runs.iterdir():
        if d.is_dir() and d.stat().st_mtime >= t0:
            for m in d.glob("*/rep1/marks/measure_end"):
                if m.stat().st_mtime >= t0:
                    mark = m
    time.sleep(0.5)
if mark is None:
    sys.exit("no measure_end mark")
t_mark = time.time()
rc, ash, err = sql("SELECT sample_ts_us, core, session_kind, state, event, class FROM sys.ash")
t_read = time.time()
rc2, ck, err2 = sql("SELECT * FROM sys.checkpoints")
rc3, st, err3 = sql("SELECT * FROM sys.settings")
rc4, mt, err4 = sql("SELECT * FROM sys.meta")
(out / "settings.txt").write_text(st)
(out / "meta_at_mark.txt").write_text(mt)
(out / "ash_raw.txt").write_text(ash)
(out / "checkpoints.txt").write_text(ck)
rows = [json.loads(l) for l in ash.splitlines() if l.startswith("[")]
summary = {"mark": str(mark), "read_after_mark_s": round(t_read - t_mark, 2), "rc": rc, "stderr": err[-500:], "rows_total": len(rows)}
if rows:
    hi = max(r[0] for r in rows)
    win = [r for r in rows if r[0] >= hi - measure * 1_000_000]
    agg = {}
    for r in win:
        k = f"{r[3]}|{r[4]}|{r[5]}|{r[2]}"
        agg[k] = agg.get(k, 0) + 1
    summary.update({"window_rule": f"samples with sample_ts_us >= max - {measure} s", "samples": len(win),
                    "by_state_event_class_kind": dict(sorted(agg.items(), key=lambda x: -x[1]))})
(out / "ash_summary.json").write_text(json.dumps(summary, indent=1))
print(json.dumps({k: summary[k] for k in ("mark", "read_after_mark_s", "rc", "rows_total") if k in summary}))
