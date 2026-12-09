#!/usr/bin/env python3
"""Copies the run's raw output into the tree's bench archive: per cell the small JSON files and a trimmed collect file."""
import json, shutil, sys
from pathlib import Path
R = Path.home() / "bench-runs/g1796789916324"
dst = Path(sys.argv[1]); dst.mkdir(parents=True, exist_ok=True)
def trim(src):
    c = json.load(open(src))
    out = {"window_ns": c.get("window_ns"), "os_start": c.get("os_start"), "os_end": c.get("os_end")}
    for w in ("engine_start", "engine_end"):
        e = c[w]
        out[w] = {k: e[k] for k in ("meta", "wait_stats", "commit_wait_spans", "commit_wait_span_histogram", "checkpoints", "access_stats") if k in e}
    return out
for cell in sorted((R / "runs").iterdir()):
    if not (cell / "summary.json").exists() and not (cell / "driver.out").exists():
        continue
    d = dst / "cells" / cell.name; d.mkdir(parents=True, exist_ok=True)
    for f in ("summary.json", "driver.json", "checks.json", "host.json", "ash.json", "cpu.json", "kds.conf"):
        if (cell / f).exists():
            shutil.copy2(cell / f, d / f)
    if (cell / "collect.json").exists() and (cell / "summary.json").exists():
        json.dump(trim(cell / "collect.json"), open(d / "collect-waits.json", "w"))
    if not (cell / "summary.json").exists() and (cell / "driver.out").exists():
        (d / "driver.out.tail").write_text((cell / "driver.out").read_text()[-3000:])
for f in ("run.py", "arms.json", "table.py", "archive.py", "locked.sh", "lockwait.txt", "progress.txt", "oltpc-g2.patch", "batch4.sh", "after3.sh", "after4.sh",
          "probe2.out", "probe3.out", "probe4.out", "crash.out", "tables2.py", "gen.py", "batch7.sh", "batch8.sh", "after5.sh", "after6.sh", "after7.sh"):
    if (R / f).exists():
        shutil.copy2(R / f, dst / f)
(dst / "probe").mkdir(exist_ok=True)
for f in (R / "probe").iterdir():
    if f.suffix in (".c", ".sh"):
        shutil.copy2(f, dst / "probe" / f.name)
