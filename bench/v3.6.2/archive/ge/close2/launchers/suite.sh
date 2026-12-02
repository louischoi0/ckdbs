#!/bin/bash
# The full suite (the push hook's range), -j4 on this host; the log is on disk.
set -u
ROOT=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
LOG=/home/ukjin/bench-runs/ge/logs/suite-$(date -u +%H%M%S).log
t0=$(date +%s)
ctest --test-dir "$ROOT/build" -LE bs-nightly -j4 > "$LOG" 2>&1
rc=$?
echo "suite rc=$rc seconds=$(( $(date +%s) - t0 )) log=$LOG"
grep -n "tests passed\|tests failed" "$LOG"
grep -n "\*\*\*Failed\|\*\*\*Timeout\|\*\*\*Exception\|(Failed)\|(Timeout)" "$LOG" | cut -c1-200 | head -30
exit $rc
