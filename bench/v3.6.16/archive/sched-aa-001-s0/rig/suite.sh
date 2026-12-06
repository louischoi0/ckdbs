#!/bin/bash
# SCHED-AA-001: Debug build of the worktree and the full suite (the pre-push hook's range: ctest -LE bs-nightly), -j4
# (tmpfs /tmp quota on this host). Run as: mlock build -- suite.sh <out dir>
set -u
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-sched-aa-001
S=${1:-/home/ukjin/bench-runs/sched-aa-001/s0}; mkdir -p "$S"; P=$S/suite.progress
ts(){ date -u '+%F %T UTC'; }
cd "$W" || exit 9
echo "[$(ts)] lock acquired; debug build at $(git rev-parse --short HEAD) ($(git describe --tags))" | tee -a "$P"
t0=$(date +%s)
scripts/build.sh > "$S/build-debug.log" 2>&1; rc=$?
t1=$(date +%s)
echo "[$(ts)] debug build exit $rc, $((t1-t0)) s" | tee -a "$P"
[ $rc -eq 0 ] || exit $rc
ctest --test-dir "$W/build" -LE bs-nightly -j4 > "$S/suite.log" 2>&1; rc=$?
t2=$(date +%s)
echo "[$(ts)] ctest exit $rc, $((t2-t1)) s" | tee -a "$P"
tail -5 "$S/suite.log" >> "$P"
echo "[$(ts)] SUITE DONE rc=$rc" | tee -a "$P"
exit $rc
