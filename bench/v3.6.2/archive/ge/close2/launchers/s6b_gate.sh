#!/bin/bash
# GE-S6 (second pass), under the build lock in one hold: the Debug build of
# the worktree again (two comments changed after the first build began), the
# full suite on it, then kds_server at the same commit by GC's recipe
# (Release, frame pointers) in GE's release build tree, into bin-s6 - the
# close's B'. Refuses an uncommitted build input: both are read for a commit.
set -u
L=/home/ukjin/bench-runs/ge/logs/s6b-times.log
ROOT=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
BIN=/home/ukjin/bench-runs/ge/bin-s6
[ "$(git -C "$ROOT" branch --show-current)" = wf-ge ] || { echo "not on wf-ge"; exit 1; }
[ -z "$(git -C "$ROOT" status --porcelain -- include src tests tools contrib sim CMakeLists.txt cmake)" ] || { echo "a build input is uncommitted"; exit 1; }
at=$(git -C "$ROOT" rev-parse --short HEAD)
echo "$(date -u +%T) gate locked $(date +%s) at $at" >> "$L"
/home/ukjin/bench-runs/ge/bin/build_debug.sh; brc=$?
echo "$(date -u +%T) debug-rebuild done $(date +%s) rc=$brc" >> "$L"
[ "$brc" = 0 ] || exit 1
/home/ukjin/bench-runs/ge/bin/suite.sh; src=$?
echo "$(date -u +%T) suite done $(date +%s) rc=$src at $at" >> "$L"
git -C "$ROOT" diff --quiet 5168f2ee3 HEAD -- tools/eqbench || { echo "eqbench differs between the arms"; exit 1; }
mkdir -p "$BIN"; cp /home/ukjin/bench-runs/ge/bin-open/eqbench "$BIN/eqbench"
t0=$(date +%s)
bash "$ROOT/bench/v3.5.3/archive/gc/build.sh" "$ROOT" /home/ukjin/bench-runs/ge/build-release "$BIN"; rrc=$?
echo "release build rc=$rrc seconds=$(( $(date +%s) - t0 )) objects=$(grep -c 'Building CXX' /home/ukjin/bench-runs/ge/build-release.build.log)"
echo "$(date -u +%T) release-build done $(date +%s) rc=$rrc at $at" >> "$L"
cat "$BIN/describe.txt" "$BIN/sha256.txt" 2>/dev/null
[ "$src" = 0 ] && [ "$rrc" = 0 ]
