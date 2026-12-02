#!/bin/bash
# Debug build of the worktree's tree, timed; the log is on disk.
set -u
ROOT=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
LOG=/home/ukjin/bench-runs/ge/logs/build-debug.log
t0=$(date +%s)
cmake -S "$ROOT" -B "$ROOT/build" -DCMAKE_BUILD_TYPE=Debug > "$LOG" 2>&1 && cmake --build "$ROOT/build" -j16 >> "$LOG" 2>&1
rc=$?
echo "build rc=$rc seconds=$(( $(date +%s) - t0 ))" | tee -a "$LOG"
grep -n "error\b" "$LOG" | head -30
exit $rc
