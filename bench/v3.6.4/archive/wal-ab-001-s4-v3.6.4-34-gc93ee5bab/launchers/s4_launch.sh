#!/bin/bash
# The pass under the host's measurement lock; the moment the lock was asked for is kept beside
# the pass's own start, so the wait for it can be said (GF's s1_launch.sh, with S4's paths).
RUN=/home/ukjin/bench-runs/wal-ab-001/s4/run
mkdir -p "$RUN"
echo "$(date -u +%T) $(date +%s) lock asked" > "$RUN/lock-asked.txt"
exec /home/ukjin/workspaces/orchestration/bin/mlock measure -- /home/ukjin/bench-runs/wal-ab-001/s4/s4_run.sh "$RUN" "$1"
