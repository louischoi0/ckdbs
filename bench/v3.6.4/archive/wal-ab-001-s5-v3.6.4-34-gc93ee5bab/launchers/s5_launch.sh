#!/bin/bash
# s5_launch.sh <run-dir> <seconds-allowed> [smoke]
# The pass under the host's measurement lock; the moment the lock was asked for is kept beside
# the pass's own start, so the wait for it can be said (GF's s1_launch.sh, with S5's paths).
RUN=$1
mkdir -p "$RUN"
echo "$(date -u +%T) $(date +%s) lock asked" > "$RUN/lock-asked.txt"
exec /home/ukjin/workspaces/orchestration/bin/mlock measure -- /home/ukjin/bench-runs/wal-ab-001/s5/s5_run.sh "$RUN" "$2" "${3:-}"
