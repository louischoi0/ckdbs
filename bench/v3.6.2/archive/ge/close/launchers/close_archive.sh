#!/bin/bash
# Copies what GE's close kept into the tree's archive (no data file, no log).
set -eu
R=/home/ukjin/bench-runs/ge
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
A=$REPO/bench/v3.6.2/archive/ge/close
mkdir -p "$A/launchers"
for c in c4-t32-a1 c4-t32-b1 c1-t32-a1 c1-t32-b1 c4-t32-b2 c4-t32-a2 c1-t32-b2 c1-t32-a2 c4-t32-a3p c4-t32-b3p c4-t32-b4 c4-t32-a4 c4-t32-a5 c4-t32-b5; do
  [ -d "$R/close/$c" ] || continue
  mkdir -p "$A/$c"
  for f in binaries.txt device.txt host.txt kds.conf out.json rc serverlog.other stopcheck window.json FAIL perf.record.txt perf.self.txt perf.yield.txt; do
    [ -f "$R/close/$c/$f" ] && cp "$R/close/$c/$f" "$A/$c/$f"
  done
  [ -f "$R/close/$c/gcsamples.jsonl" ] && gzip -9 -c "$R/close/$c/gcsamples.jsonl" > "$A/$c/gcsamples.jsonl.gz"
  [ -f "$R/close/$c.dev.jsonl" ] && cp "$R/close/$c.dev.jsonl" "$A/$c.dev.jsonl"
done
for l in close_build.sh close_run.sh close_launch.sh close_perf.sh close_perf_launch.sh close_more.sh close_more_launch.sh close_archive.sh; do cp "$R/bin/$l" "$A/launchers/$l"; done
cp "$R/close/progress" "$A/progress"; cp "$R/close/watchdog" "$A/watchdog"; cp "$R/close/probe.txt" "$A/probe.txt"
{ echo "A $(cat "$R/bin-open/describe.txt")"; echo "B $(cat "$R/bin-s1/describe.txt")"; } > "$A/binaries-describe.txt"
cat "$R/bin-open/sha256.txt" "$R/bin-s1/sha256.txt" > "$A/binaries-sha256.txt"
cp "$R/build-release.build.log" "$A/build-open.build.log"
du -sh "$A"
