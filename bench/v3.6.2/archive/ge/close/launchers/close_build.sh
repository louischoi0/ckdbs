#!/bin/bash
# GE-S6, the close's A: kds_server at the commit GE opened from (5168f2ee3),
# GC's recipe (Release, frame pointers), incrementally in GE's release build
# tree, into bin-open. The worktree is switched to the opening commit for the
# build and back to wf-ge whatever the build returned. B is GE-S1's binary
# (bin-s1, 3ddad5856): no build input changed after it.
set -u
src=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
open=5168f2ee3
bin=/home/ukjin/bench-runs/ge/bin-open
[ "$(git -C "$src" branch --show-current)" = wf-ge ] || { echo "not on wf-ge"; exit 1; }
[ -z "$(git -C "$src" status --porcelain)" ] || { echo "tree is dirty"; exit 1; }
git -C "$src" diff --quiet "$open" wf-ge -- tools/eqbench || { echo "eqbench differs between the arms"; exit 1; }
mkdir -p "$bin"; cp /home/ukjin/bench-runs/ge/bin-s1/eqbench "$bin/eqbench"
git -C "$src" switch -q --detach "$open" || { echo "switch failed"; exit 1; }
t0=$(date +%s)
bash "$src/bench/v3.5.3/archive/gc/build.sh" "$src" /home/ukjin/bench-runs/ge/build-release "$bin"
rc=$?
echo "release build rc=$rc seconds=$(( $(date +%s) - t0 ))"
git -C "$src" switch -q wf-ge || echo "SWITCH BACK FAILED"
echo "back on $(git -C "$src" branch --show-current) at $(git -C "$src" rev-parse --short HEAD)"
grep -c "Building CXX" /home/ukjin/bench-runs/ge/build-release.build.log
exit $rc
