#!/bin/bash
# Copies what GF-S2's pass kept into the tree's archive (no data file, no log), with its
# launchers, its plan and the summary's script; then prints the summary.
set -eu
R=/home/ukjin/bench-runs/gf
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gf
A=$REPO/bench/v3.6.2/archive/gf/s2
mkdir -p "$A/launchers"
while read -r c _; do
  mkdir -p "$A/$c"
  for f in binaries.txt device.txt host.txt kds.conf out.json rc serverlog.other stopcheck window.json wcpu.txt FAIL; do
    [ -f "$R/s2/run/$c/$f" ] && cp "$R/s2/run/$c/$f" "$A/$c/$f"
  done
  [ -f "$R/s2/run/$c/gcsamples.jsonl" ] && gzip -9 -c "$R/s2/run/$c/gcsamples.jsonl" > "$A/$c/gcsamples.jsonl.gz"
  [ -f "$R/s2/run/$c.dev.jsonl" ] && cp "$R/s2/run/$c.dev.jsonl" "$A/$c.dev.jsonl"
  [ -f "$R/s2/run/$c.bodies" ] && sed "s|$R/s2/run/||" "$R/s2/run/$c.bodies" > "$A/$c.bodies"
done < "$R/s2/run/cells.txt"
for f in cells.txt progress watchdog probe.txt; do [ -f "$R/s2/run/$f" ] && cp "$R/s2/run/$f" "$A/$f"; done
for l in s2_run.sh s2_launch.sh s2_archive.sh; do cp "$R/bin/$l" "$A/launchers/$l"; done
cp "$R/s2/plan.md" "$A/plan.md"; cp "$R/s2/s2_summ.py" "$A/s2_summ.py"; cp "$R/s2/s2_reactor.py" "$A/s2_reactor.py"
cp "$R/s2/times.log" "$A/times.log"; cp "$R/s2/results.tmpl.md" "$A/results.tmpl.md"
[ -f "$R/s2/run/lock-asked.txt" ] || { echo "no lock-asked.txt: the wait for the lock is not known"; exit 1; }
echo "asked $(cut -d' ' -f1,2 "$R/s2/run/lock-asked.txt") started $(head -1 "$R/s2/run/progress")" > "$A/lock-waits.txt"
{ echo "A $(tr '\n' ' ' < "$R/bin-a/describe.txt")"; echo "arm (the spikes' binary, KDS_GE_BODY_POOL_DIR set) $(tr '\n' ' ' < "$R/bin-s/describe.txt")"
  echo "syncbench4 (the probe; GE-S2's) $(sha256sum "$R/bin/syncbench4" | cut -d' ' -f1)"; } > "$A/binaries-describe.txt"
sha256sum "$R/bin-a/kds_server" "$R/bin-s/kds_server" "$R/bin-a/eqbench" | sed "s|$R/||" > "$A/binaries-sha256.txt"
cd "$A"
GE=../../ge; S1=../s1
CELLS=$(cut -d' ' -f1 cells.txt | while read -r c; do [ -f "$c/out.json" ] && echo "$c"; done)
kst() { cut -d'{' -f1 "$1" | awk '{ split($1, t, ":"); printf "%02d:%s:%s (KST)", (t[1] + 9) % 24, t[2], t[3]; $1 = ""; print }'; }
{
  echo "# GF-S2: the tables, as s2_archive.sh printed them from this archive"; echo
  python3 -I s2_summ.py .
  echo; echo "## The server's threads over each window (s1_threads.py)"; echo
  python3 -I $S1/s1_threads.py $CELLS | grep -v 'others (0 threads)'
  echo; echo "## The reactor's thread over each window (s2_reactor.py; blocked = the window less its time on a CPU and its wait for one)"; echo
  python3 -I s2_reactor.py $CELLS
  echo; echo "## gesumm.py"; echo
  python3 -I $GE/gesumm.py $CELLS
  echo; echo "## Waits (s1_waits.py; every cell collects its waits through ASH, the last run of each arm of each group is the last run of bench/README.md's rule)"; echo
  python3 -I $S1/s1_waits.py $CELLS
  echo; echo "## The device's own counters over each cell's window (devsumm.py)"; echo
  python3 -I $GE/devsumm.py $(for c in $CELLS; do echo "cell:$c:$c.dev.jsonl"; done)
  echo; echo "## The device's state by the lone syncer, 6 s a line, before every cell (probe.txt)"; echo
  echo '```'; kst probe.txt; echo '```'
  echo; echo "## progress (the archived file's times are UTC; converted here)"; echo; echo '```'; kst progress; echo '```'
} > summary.md
du -sh "$A"; find "$A" -type f | wc -l; wc -l summary.md
