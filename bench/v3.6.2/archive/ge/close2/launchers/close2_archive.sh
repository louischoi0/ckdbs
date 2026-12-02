#!/bin/bash
# Copies what GE's second close A/B kept into the tree's archive (no data file, no log).
#
# **The run directory's tags are wrong for the second cell of every pair**:
# close2_run.sh's probe() assigns `n`, which is pair()'s local (bash scopes a
# local dynamically), so the second cell was tagged with the first cell's
# probe count (`c4-t32-b45408` for `c4-t32-b1`). The binary and the core
# count are passed apart from `n` and are right. This script gives each cell
# the tag of its place in the run's order - the k-th "cell <tag>" line of
# progress is the k-th cell of the order close2_run.sh writes - checks each
# against the binary its binaries.txt names, and keeps the mapping in
# tag-map.txt. progress is archived as it was written.
set -eu
R=/home/ukjin/bench-runs/ge
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
A=$REPO/bench/v3.6.2/archive/ge/close2
ORDER="c4-t32-a1 c4-t32-b1 c4-t32-b2 c4-t32-a2 c4-t32-a3 c4-t32-b3 c4-t32-b4 c4-t32-a4 c1-t32-a1 c1-t32-b1
       c4-t32-a5 c4-t32-b5 c4-t32-b6 c4-t32-a6 c4-t32-a7 c4-t32-b7 c4-t32-b8 c4-t32-a8 c1-t32-b2 c1-t32-a2"
mkdir -p "$A/launchers"
: > "$A/tag-map.txt"
ran=$(grep -E '^[0-9:]+ cell [^ ]+$' "$R/close2/progress" | awk '{print $3}')
set -- $ORDER
for was in $ran; do
  c=$1; shift
  d=$R/close2/$was
  [ -d "$d" ] || { echo "no directory for $was"; exit 1; }
  case "$c" in *-a?) want=bin-open ;; *) want=bin-s6 ;; esac
  grep -q "/$want/kds_server" "$d/binaries.txt" || { echo "$was is not $want: not $c"; exit 1; }
  grep -q "^cores = ${c:1:1}\$" "$d/kds.conf" || { echo "$was has not ${c:1:1} cores: not $c"; exit 1; }
  echo "$c ran as $was ($want, $(grep '^cores' "$d/kds.conf"))" >> "$A/tag-map.txt"
  mkdir -p "$A/$c"
  for f in binaries.txt device.txt host.txt kds.conf out.json rc serverlog.other stopcheck window.json FAIL; do
    [ -f "$d/$f" ] && cp "$d/$f" "$A/$c/$f"
  done
  [ -f "$d/gcsamples.jsonl" ] && gzip -9 -n -c "$d/gcsamples.jsonl" > "$A/$c/gcsamples.jsonl.gz"
  [ -f "$R/close2/$was.dev.jsonl" ] && cp "$R/close2/$was.dev.jsonl" "$A/$c.dev.jsonl"
done
echo "not run (cut at the cap): $*" >> "$A/tag-map.txt"
for l in s6b_debug_launch.sh s6b_gate.sh s6b_gate_launch.sh build_debug.sh suite.sh close2_run.sh close2_launch.sh close2_archive.sh s3_probe.sh; do cp "$R/bin/$l" "$A/launchers/$l"; done
cp "$R/close2/progress" "$A/progress"; cp "$R/close2/watchdog" "$A/watchdog"; cp "$R/close2/probe.txt" "$A/probe.txt"
cp "$R/logs/s6b-times.log" "$A/gate-times.log"
{ echo "A $(cat "$R/bin-open/describe.txt")"; echo "B' $(cat "$R/bin-s6/describe.txt")"; } > "$A/binaries-describe.txt"
cat "$R/bin-open/sha256.txt" "$R/bin-s6/sha256.txt" > "$A/binaries-sha256.txt"
cp "$R/build-release.build.log" "$A/build-s6.build.log"
cat "$A/tag-map.txt"
du -sh "$A"
