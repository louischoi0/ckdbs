#!/bin/bash
# The second A/B's launcher: the lock's wait is the gap between "asked" and
# "locked". CAP (seconds) is passed through to close2_run.sh.
RUN=/home/ukjin/bench-runs/ge/close2; mkdir -p "$RUN"
[ -x /home/ukjin/bench-runs/ge/bin-s6/kds_server ] || { echo "bin-s6 has no kds_server"; exit 1; }
echo "$(date -u +%T) asked $(date +%s)" >> "$RUN/progress"
CAP=${CAP:?} /home/ukjin/workspaces/orchestration/bin/mlock measure -- /home/ukjin/bench-runs/ge/bin/close2_run.sh
rc=$?
echo "$(date -u +%T) returned $(date +%s) rc=$rc" >> "$RUN/progress"
exit $rc
