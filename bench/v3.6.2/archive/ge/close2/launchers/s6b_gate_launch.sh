#!/bin/bash
# The lock's wait is the gap between "gate asked" and "gate locked".
L=/home/ukjin/bench-runs/ge/logs/s6b-times.log
echo "$(date -u +%T) gate asked $(date +%s)" >> "$L"
/home/ukjin/workspaces/orchestration/bin/mlock build -- /home/ukjin/bench-runs/ge/bin/s6b_gate.sh
rc=$?
echo "$(date -u +%T) gate returned $(date +%s) rc=$rc" >> "$L"
exit $rc
