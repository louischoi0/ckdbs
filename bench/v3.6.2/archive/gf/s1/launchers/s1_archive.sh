#!/bin/bash
# Copies what GF-S1's pass kept into the tree's archive (no data file, no log), with its
# launchers, its plan, the spikes' diff and the summary's script; then prints the summary.
set -eu
R=/home/ukjin/bench-runs/gf
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gf
A=$REPO/bench/v3.6.2/archive/gf/s1
mkdir -p "$A/launchers"
while read -r c _; do
  mkdir -p "$A/$c"
  for f in binaries.txt device.txt host.txt kds.conf out.json rc serverlog.other stopcheck window.json FAIL; do
    [ -f "$R/s1/run/$c/$f" ] && cp "$R/s1/run/$c/$f" "$A/$c/$f"
  done
  [ -f "$R/s1/run/$c/gcsamples.jsonl" ] && gzip -9 -c "$R/s1/run/$c/gcsamples.jsonl" > "$A/$c/gcsamples.jsonl.gz"
  [ -f "$R/s1/run/$c.dev.jsonl" ] && cp "$R/s1/run/$c.dev.jsonl" "$A/$c.dev.jsonl"
  [ -f "$R/s1/run/$c.bodies" ] && sed "s|$R/s1/run/||" "$R/s1/run/$c.bodies" > "$A/$c.bodies"
done < "$R/s1/run/cells.txt"
for f in cells.txt progress watchdog probe.txt; do cp "$R/s1/run/$f" "$A/$f"; done
for l in s1_build.sh s1_pool.sh s1_probe.sh s1_smoke.sh s1_run.sh s1_launch.sh s1_archive.sh resolve_rows.py s1_tmpl_review.py s1_order_marks.py s1_registers.py s1_order_review.py wait_file.sh; do cp "$R/bin/$l" "$A/launchers/$l"; done
cp "$R/s1/plan.md" "$A/plan.md"; cp "$R/s1/spikes.diff" "$A/spikes.diff"; cp "$R/s1/s1_summ.py" "$A/s1_summ.py"; cp "$R/s1/s1_threads.py" "$A/s1_threads.py"; cp "$R/s1/s1_waits.py" "$A/s1_waits.py"; cp "$R/s1/results.tmpl.md" "$R/s1/s1_results.py" "$A/"
cp "$R/s1/times.log" "$A/times.log"; cp "$R/s1/s1_marks.md" "$R/s1/s1_stagelog.md" "$A/launchers/"
echo "asked $(cut -d' ' -f1,2 "$R/s1/run/lock-asked.txt") started $(head -1 "$R/s1/run/progress")" > "$A/lock-waits.txt"
{ echo "A $(tr '\n' ' ' < "$R/bin-a/describe.txt")"; echo "S (the spikes) $(tr '\n' ' ' < "$R/bin-s/describe.txt")"
  echo "syncbench4 (the probe; GE-S2's, copied from bench-runs/ge/bin) $(sha256sum "$R/bin/syncbench4" | cut -d' ' -f1)"; } > "$A/binaries-describe.txt"
cat "$R/bin-a/sha256.txt" "$R/bin-s/sha256.txt" > "$A/binaries-sha256.txt"
cd "$A"
GC=../../../../v3.5.3/archive/gc; GE=../../ge
CELLS=$(cut -d' ' -f1 cells.txt | while read -r c; do [ -f "$c/out.json" ] && echo "$c"; done)
kst() { cut -d'{' -f1 "$1" | awk '{ split($1, t, ":"); printf "%02d:%s:%s (KST)", (t[1] + 9) % 24, t[2], t[3]; $1 = ""; print }'; }
{
  echo "# GF-S1: the tables, as s1_archive.sh printed them from this archive"; echo
  python3 -I s1_summ.py .
  echo; echo "## The server's threads over each window (s1_threads.py)"; echo
  python3 -I s1_threads.py $CELLS
  echo; echo "## gesumm.py"; echo
  python3 -I $GE/gesumm.py $CELLS
  echo; echo "## Waits (last run) (s1_waits.py; every cell is run once and is its own last run)"; echo
  python3 -I s1_waits.py $CELLS
  echo; echo "## The device's own counters over each cell's window (devsumm.py)"; echo
  python3 -I $GE/devsumm.py $(for c in $CELLS; do echo "cell:$c:$c.dev.jsonl"; done)
  echo; echo "## The device's state by the lone syncer, 6 s a line (probe.txt)"; echo
  echo '```'; kst probe.txt; echo '```'
  echo; echo "## progress"; echo; echo '```'; cat progress; echo '```'
} > summary.md
du -sh "$A"; find "$A" -type f | wc -l; wc -l summary.md
