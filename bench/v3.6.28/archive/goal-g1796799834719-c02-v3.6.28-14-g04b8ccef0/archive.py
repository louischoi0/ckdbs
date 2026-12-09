#!/usr/bin/env python3
"""Copies goal run G1796799834719's raw output into the tree's bench archive: per cell the small JSON files and a trimmed
collect file (the meta, wait statistics, commit-wait spans and histograms, checkpoints; the lock-wait and statement lists left out)."""
import json, shutil, subprocess, sys
from pathlib import Path
R = Path.home() / "bench-runs/g1796799834719"
dst = Path(sys.argv[1]); dst.mkdir(parents=True, exist_ok=True)
def trim(src):
    c = json.load(open(src))
    out = {"window_ns": c.get("window_ns"), "os_start": c.get("os_start"), "os_end": c.get("os_end")}
    for w in ("engine_start", "engine_end"):
        e = c.get(w) or {}
        out[w] = {k: e[k] for k in ("meta", "wait_stats", "commit_wait_spans", "commit_wait_span_histogram", "checkpoints", "access_stats") if k in e}
    return out
SMALL = ("summary.json", "driver.json", "checks.json", "host.json", "host_load.json", "ash.json", "cpu.json", "kds.conf", "settings.json", "version.txt", "syscalls.json")
def cell(src, name):
    d = dst / "cells" / name; d.mkdir(parents=True, exist_ok=True)
    for f in SMALL:
        if (src / f).exists():
            shutil.copy2(src / f, d / f)
    if (src / "collect.json").exists():
        json.dump(trim(src / "collect.json"), open(d / "collect-waits.json", "w"))
# batch 1: the short cells of the pool bound alone (this run's own runner)
for c in sorted((R / "runs").iterdir()):
    if (c / "summary.json").exists():
        cell(c, "b1-" + c.name)
# the archive-method cells (the private copy of the archive's harness)
names = {"DBC02-PGS-17.12-AD": "pg", "DBC02-KDS-v3.6.28-ZA": "za", "DBC02-KDS-v3.6.28-ZD": "zd"}
stock = {"DBC02-KDS-v3.6.28-SA": "sa", "DBC02-KDS-v3.6.28-SD": "sd"}  # the stock-driver pair: one run, cells sa-1 and sd-1
runs = sorted(p for p in (R / "dpa-runs").iterdir() if p.is_dir())
dn = {"pg": 0, "kds": 0}
for n, run in enumerate(runs, 1):
    if n <= 2:      # the first session's two runs: pg-1 za-1 zd-1, then zd-2 za-2
        for cid, short in names.items():
            if (run / cid / "rep1" / "driver.json").exists():
                cell(run / cid / "rep1", f"{short}-{n}")
    elif run.name.endswith("-smoke"):   # the stock-driver screening pair
        for cid, short in stock.items():
            if (run / cid / "rep1" / "driver.json").exists():
                cell(run / cid / "rep1", f"{short}-1")
    else:           # the decisive batch: one run a cell, in the order they ran
        for cdir in sorted(run.glob("DBC02-*")):
            if (cdir / "rep1" / "driver.json").exists():
                side = "pg" if "PGS" in cdir.name else "kds"
                dn[side] += 1
                cell(cdir / "rep1", f"d-{side}-{dn[side]}")
for f in ("run.py", "arms.json", "archive.py", "locked.sh", "lockwait.txt", "progress.txt", "batch1.sh", "after1.sh", "suite2.sh", "suite2-forced.txt", "dpa-run.sh", "dpa-run.log", "build-rel.sh", "chain3.sh", "dpa-stock.sh", "dpa-stock.log", "mkstock.py", "crash-g800.out", "gap-test.log", "decisive.sh", "decisive.log", "mkdocs.py", "results.tmpl.md", "submission.tmpl.md"):
    if (R / f).exists():
        shutil.copy2(R / f, dst / f)
(dst / "probe").mkdir(exist_ok=True)
for f in (R / "probe").iterdir():
    if f.suffix in (".c", ".sh"):
        shutil.copy2(f, dst / "probe" / f.name)
(dst / "harness").mkdir(exist_ok=True)
for f in ("configs/KDS-v3.6.28-ZA.json", "configs/KDS-v3.6.28-ZD.json", "configs/PGS-17.12-AD.json", "configs/KDS-v3.6.28-SA.json", "configs/KDS-v3.6.28-SD.json"):
    shutil.copy2(R / "dpa" / f, dst / "harness" / Path(f).name)
# what the private harness copy changes against the archive's own run.py
diff = subprocess.run(["diff", "-u", "/home/ukjin/workspaces/db-perf-archive/harness/run.py", str(R / "dpa/harness/run.py")], capture_output=True, text=True).stdout
(dst / "harness" / "run.py.diff").write_text(diff)
for f in ("suite1.log", "suite-on.log", "suite-off.log", "suite-fix.log"):
    if (R / f).exists():
        t = (R / f).read_text(errors="replace")
        i = t.rfind("tests passed")
        (dst / (f + ".tail")).write_text(t[max(0, t.rfind("\n", 0, max(0, i - 200))):])
