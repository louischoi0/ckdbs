#!/bin/bash
# GE-S3: the arm's binary, GC's recipe, incrementally in GE-S1's build tree
# (one source file differs from 3ddad5856), into bin-s3arm.
set -u
src=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
[ "$(git -C "$src" branch --show-current)" = ge-s3-arm-no-body-in-window ] || { echo "not on the arm's branch"; exit 1; }
git -C "$src" diff --quiet HEAD || { echo "tree is dirty"; exit 1; }
bin=/home/ukjin/bench-runs/ge/bin-s3arm
mkdir -p "$bin"; cp /home/ukjin/bench-runs/ge/bin-s1/eqbench "$bin/eqbench"
t0=$(date +%s)
bash "$src/bench/v3.5.3/archive/gc/build.sh" "$src" /home/ukjin/bench-runs/ge/build-release "$bin"
echo "release build rc=$? seconds=$(( $(date +%s) - t0 ))"
