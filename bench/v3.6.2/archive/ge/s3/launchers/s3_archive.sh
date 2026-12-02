#!/bin/bash
# Copies what GE-S3's passes kept into the tree's archive (no data file, no log).
set -eu
R=/home/ukjin/bench-runs/ge
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
A=$REPO/bench/v3.6.2/archive/ge/s3
cellcp() {  # run-dir cell dst-dir
  mkdir -p "$3/$2"
  for f in binaries.txt device.txt host.txt kds.conf out.json rc serverlog.other stopcheck window.json FAIL; do
    [ -f "$1/$2/$f" ] && cp "$1/$2/$f" "$3/$2/$f"
  done
  [ -f "$1/$2/gcsamples.jsonl" ] && gzip -9 -c "$1/$2/gcsamples.jsonl" > "$3/$2/gcsamples.jsonl.gz"
  [ -f "$1/$2.dev.jsonl" ] && cp "$1/$2.dev.jsonl" "$3/$2.dev.jsonl"
  [ -f "$1/$2.bodies" ] && cp "$1/$2.bodies" "$3/$2.bodies"
  return 0
}
for c in c4-t32-a1 c4-t32-b1 c4-t32-b2 c4-t32-a2 c8-t32-a1 c8-t32-b1; do cellcp "$R/s3" "$c" "$A/pass1"; done
for c in c4-t32-a1 c4-t32-b1 c4-t32-b2 c4-t32-a2 c8-t32-a1 c8-t32-b1 c8-t32-b2 c8-t32-a2 c1-t32-a1 c1-t32-b1 c1-t32-b2 c1-t32-a2; do cellcp "$R/s3b" "$c" "$A"; done
mkdir -p "$A/launchers"
for l in s3_run.sh s3_build.sh s3_smoke.sh s3_build2.sh s3_pool.sh s3_probe.sh s3b_run.sh s3c_run.sh s3d_run.sh s3_arm_patch.py s3_arm2_patch.py s3_archive.sh; do cp "$R/bin/$l" "$A/launchers/$l"; done
cp "$R/s3/progress" "$A/pass1/progress"; cp "$R/s3/watchdog" "$A/pass1/watchdog"; cp "$R/s3/probe.txt" "$A/pass1/probe.txt"
cp "$R/s3b/progress" "$A/progress"; cp "$R/s3b/watchdog" "$A/watchdog"; cp "$R/s3b/probe.txt" "$A/probe.txt"
{ echo "s3 (first pass) asked $(cut -d' ' -f3 "$R/s3/lock-asked.txt") started $(head -1 "$R/s3/progress")"
  echo "s3b (second pass) asked $(cut -d' ' -f3 "$R/s3b/lock-asked.txt") started $(head -1 "$R/s3b/progress")"
  echo "s3c (second pass, continued) asked $(cut -d' ' -f3 "$R/s3b/lock-asked-c.txt") started $(grep 'start (continued' "$R/s3b/progress")"
  echo "s3d (the one-core pair after the review) asked $(cut -d' ' -f3 "$R/s3b/lock-asked-d.txt") started $(grep 'start (the one-core pair' "$R/s3b/progress")"; } > "$A/lock-waits.txt"
cp "$R/s3b/c4-t32-b2-refused.stdout.log" "$A/c4-t32-b2-refused.stdout.log"
{ echo "A $(cat "$R/bin-s1/describe.txt")"; echo "B, first pass $(cat "$R/bin-s3arm/describe.txt")"; echo "B, second pass $(cat "$R/bin-s3arm2/describe.txt")"; } > "$A/binaries-describe.txt"
cat "$R/bin-s1/sha256.txt" "$R/bin-s3arm/sha256.txt" "$R/bin-s3arm2/sha256.txt" > "$A/binaries-sha256.txt"
git -C "$REPO" diff 3ddad5856 82713f502 -- src > "$A/arm-first-pass.diff"
git -C "$REPO" diff 3ddad5856 7b5b8b8f9 -- src > "$A/arm.diff"
du -sh "$A"; find "$A" -type f | wc -l
