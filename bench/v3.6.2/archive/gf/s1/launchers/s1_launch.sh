#!/bin/bash
# The pass under the measurement lock; the moment the lock was asked for is kept beside the
# pass's own start, so the wait for it can be said.
RUN=/home/ukjin/bench-runs/gf/s1/run
mkdir -p "$RUN"
echo "$(date -u +%T) $(date +%s) lock asked" > "$RUN/lock-asked.txt"
exec /home/ukjin/workspaces/orchestration/bin/mlock measure -- /home/ukjin/bench-runs/gf/bin/s1_run.sh "$RUN" "$1"
