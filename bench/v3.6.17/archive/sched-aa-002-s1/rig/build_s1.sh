#!/bin/bash
# SCHED-AA-002-S1: a copy of the worktree's HEAD (git archive), S0's counter spike, P5's and then S1's applied to the
# copy, a Release build of kds_server from it, the binary copied and hashed. Run as: mlock build -- build_s1.sh
set -u
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-sched-aa-002
S=/home/ukjin/bench-runs/sched-aa-002/s1
BIN=/home/ukjin/bench-runs/sched-aa-002/bin
SRC=$S/src-s1; B=$S/build-release-s1; P=$S/build.progress
ts(){ date -u '+%F %T UTC'; }
mkdir -p "$S/bin"
echo "[$(ts)] lock acquired; S1 spike build (P5 + the writer self-ask + H6 no_round breakdown) from $(git -C $W rev-parse --short HEAD) ($(git -C $W describe --tags))" | tee -a "$P"
t0=$(date +%s)
if [ ! -d "$SRC" ]; then
  mkdir -p "$SRC"
  git -C "$W" archive --format=tar HEAD | tar -x -C "$SRC" || exit 3
  python3 "$BIN/apply_spike.py" "$SRC" >> "$P" 2>&1 || { echo "[$(ts)] apply (S0's) failed" | tee -a "$P"; exit 4; }
  python3 "$BIN/apply_p5.py" "$SRC" >> "$P" 2>&1 || { echo "[$(ts)] apply (P5's) failed" | tee -a "$P"; exit 4; }
  python3 /home/ukjin/bench-runs/sched-aa-002/s1/bin/apply_s1.py "$SRC" >> "$P" 2>&1 || { echo "[$(ts)] apply (S1's) failed" | tee -a "$P"; exit 4; }
fi
cmake -S "$SRC" -B "$B" -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_SIM=OFF -DKDS_BUILD_TESTS=OFF > "$S/build-release.log" 2>&1 || { echo "[$(ts)] configure failed" | tee -a "$P"; exit 5; }
cmake --build "$B" --target kds_server -j"$(nproc)" >> "$S/build-release.log" 2>&1; rc=$?
t1=$(date +%s)
echo "[$(ts)] release build exit $rc, $((t1-t0)) s" | tee -a "$P"
[ $rc -eq 0 ] || { grep -n "error" "$S/build-release.log" | head -20 >> "$P"; exit $rc; }
cp "$B/kds_server" "$S/bin/kds_server-s1"
sha256sum "$S/bin/kds_server-s1" | tee -a "$P"
echo "[$(ts)] BUILD DONE" | tee -a "$P"
