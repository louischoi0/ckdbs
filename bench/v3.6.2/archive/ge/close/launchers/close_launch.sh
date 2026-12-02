#!/bin/bash
# The close's launcher: the lock's wait is the gap between "asked" and "locked".
RUN=/home/ukjin/bench-runs/ge/close; mkdir -p "$RUN"
echo "$(date -u +%T) asked $(date +%s)" >> "$RUN/progress"
/home/ukjin/workspaces/orchestration/bin/mlock measure -- /home/ukjin/bench-runs/ge/bin/close_run.sh
echo "$(date -u +%T) returned $(date +%s) rc=$?" >> "$RUN/progress"
