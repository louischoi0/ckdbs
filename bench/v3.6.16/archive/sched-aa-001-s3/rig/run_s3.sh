#!/bin/bash
# SCHED-AA-001-S3: one C02 rep of the P4 spike binary on KDS-0019's settings (S0's and S2's cell), DEV-GATED, its
# measured window cut into windows whose arm the sidecar switches (sidecar_s3.py: ABCCBA BCAACB CABBAC ...).
# Usage: run_s3.sh <tag> <rampup s> <measure s> <window s> <gate: 1|0>. Run under `mlock measure -- run_s3.sh ...`.
# A measurement of another session in flight (an `oltpc run`; such a session may hold no mlock) is waited out first.
set -u
TAG=$1; RAMP=$2; MEAS=$3; WIN=$4; GATE=$5
S=~/bench-runs/sched-aa-001/s3; BIN=~/bench-runs/sched-aa-001/bin; P=$S/progress
SPIKE=$S/bin/kds_server-p4; PORT=15629; CASE=DBC02-KDS-0019
ts(){ date -u '+%F %T UTC'; }
echo "[$(ts)] $TAG: lock acquired" | tee -a $P
w=0
while pgrep -f "oltpc run " > /dev/null; do
  [ $w -eq 0 ] && echo "[$(ts)] $TAG: another session's measurement is in flight; waiting" | tee -a $P
  sleep 10; w=$((w+10)); [ $w -ge 1800 ] && { echo "[$(ts)] $TAG: still in flight after 1800 s" | tee -a $P; exit 3; }
done
[ $w -gt 0 ] && echo "[$(ts)] $TAG: waited $w s for the other measurement" | tee -a $P
if [ "$GATE" = 1 ]; then
  echo "[$(ts)] $TAG: gate (90 s idle, lone-syncer probe >= 73,332)" | tee -a $P
  $BIN/gate.sh $S/probe.log || { echo "[$(ts)] $TAG: gate not admitted" | tee -a $P; exit 2; }
  tail -1 $S/probe.log >> $P
fi
cat /proc/loadavg >> $P
pgrep -a -f "cc1plus|cmake --build|ctest" >> $P
rm -f $S/p4.kd $S/p4.k ~/bench-runs/sched-aa-001/s2/p5.on
cd ~/workspaces/db-perf-archive
t0=$(date +%s)
# the sidecar is pinned to CPU 13 (the server has 0-7, the driver 8-11, the collector 12), as S2's rep2
taskset -c 13 python3 $BIN/sidecar_s3.py ~/bench-runs/dpa/runs $t0 $PORT $MEAS $WIN $S/side-$TAG $SPIKE > $S/side-$TAG.log 2>&1 &
sc=$!
echo "[$(ts)] $TAG: rep $CASE --binary p4, $RAMP s + $MEAS s, windows of $WIN s" | tee -a $P
python3 harness/run.py $CASE --binary $SPIKE --reps 1 --rampup $RAMP --measure $MEAS --idle 0 --attempts 1 --max-quiet-wait 120 > $S/run-$TAG.log 2>&1; rc=$?
echo "[$(ts)] $TAG: harness exit $rc" | tee -a $P; tail -4 $S/run-$TAG.log | cut -c1-400 >> $P
if [ $rc -ne 0 ]; then kill $sc 2>/dev/null; rm -f $S/p4.kd $S/p4.k; echo "[$(ts)] $TAG: RUN FAILED" | tee -a $P; exit $rc; fi
wait $sc; echo "[$(ts)] $TAG: sidecar: $(cat $S/side-$TAG.log)" | tee -a $P
rm -f $S/p4.kd $S/p4.k
echo "[$(ts)] $TAG: RUN DONE" | tee -a $P
