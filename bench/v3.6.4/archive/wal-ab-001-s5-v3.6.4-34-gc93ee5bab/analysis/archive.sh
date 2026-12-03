#!/bin/bash
# Re-runnable: builds the S5 archive from the run directory and the analysis directory.
set -eu
RUN=/home/ukjin/bench-runs/wal-ab-001/s5/run
S5=/home/ukjin/bench-runs/wal-ab-001/s5
AN=$S5/an
A=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip/bench/v3.6.4/archive/wal-ab-001-s5-v3.6.4-34-gc93ee5bab
rm -rf "$A"
mkdir -p "$A/launchers" "$A/smoke" "$A/analysis"
for d in "$RUN"/r?c?-*/; do
  t=$(basename "$d")
  [ -d "$d" ] || continue
  mkdir -p "$A/$t"
  for f in binaries.txt device.txt host.txt kds.conf out.json rc serverlog.other status.cell stderr.head stopcheck window.json; do
    [ -e "$d/$f" ] && cp "$d/$f" "$A/$t/$f"
  done
  gzip -9 -c "$d/gcsamples.jsonl" > "$A/$t/gcsamples.jsonl.gz"
  cp "$RUN/$t.dev.jsonl" "$A/$t.dev.jsonl"
  gzip -9 -c "$RUN/$t.side.jsonl" > "$A/$t.side.jsonl.gz"
  cp "$RUN/$t.log" "$A/$t.log"
done
for f in progress watchdog probe.txt cells.txt lock-asked.txt; do cp "$RUN/$f" "$A/$f"; done
cp $S5/gesumm.md "$A/gesumm.md"
cp /home/ukjin/bench-runs/wal-ab-001/s4/binaries-sha256.txt "$A/binaries-sha256.txt"
cp $S5/smoke/progress "$A/smoke/progress"
gzip -9 -c $S5/smoke/smoke-w.side.jsonl > "$A/smoke/smoke-w.side.jsonl.gz"
for f in plan.md s5_run.sh s5_launch.sh s5side.py cacheprobe.sh; do cp "$S5/$f" "$A/launchers/$f"; done
cp $AN/*.py $AN/*.sh "$A/analysis/"
mkdir -p "$A/analysis/tables"
cp $AN/tables/*.md $AN/tables/*.txt "$A/analysis/tables/"
gzip -9 -c $AN/tables/persecond.json > "$A/analysis/tables/persecond.json.gz"
du -sh "$A"
