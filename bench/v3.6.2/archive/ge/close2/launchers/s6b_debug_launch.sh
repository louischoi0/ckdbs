#!/bin/bash
# GE-S6 (second pass): the Debug build of the worktree, under the build lock.
# The lock's wait is the gap between "asked" and the build script's own start.
L=/home/ukjin/bench-runs/ge/logs/s6b-times.log
echo "$(date -u +%T) debug-build asked $(date +%s)" >> "$L"
/home/ukjin/workspaces/orchestration/bin/mlock build -- /home/ukjin/bench-runs/ge/bin/build_debug.sh
rc=$?
echo "$(date -u +%T) debug-build returned $(date +%s) rc=$rc" >> "$L"
exit $rc
