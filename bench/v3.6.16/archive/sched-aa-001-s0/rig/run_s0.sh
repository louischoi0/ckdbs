#!/bin/bash
# SCHED-AA-001-S0: one C02 rep of the counter-spike binary on KDS-0019's settings (KDS-0015's on a dev binary with
# reclaim_skip_ids = 0, its default: cores = 8 on P-cores 0-7, group, ring, checkpoint_interval_ms 5000, templates
# mixed), DEV-GATED. KDS-0019 and not KDS-0021: another session's harness run holds KDS-0021's data dir and port.
# Usage: run_s0.sh <tag> <rampup s> <measure s> <gate: 1|0>. Run under `mlock measure -- run_s0.sh ...`.
# A measurement of another session in flight (an `oltpc run`; that session holds no mlock) is waited out first.
set -u
TAG=$1; RAMP=$2; MEAS=$3; GATE=$4
S=~/bench-runs/sched-aa-001/s0; BIN=~/bench-runs/sched-aa-001/bin; P=$S/progress
SPIKE=$S/bin/kds_server-spike; PORT=15629; CASE=DBC02-KDS-0019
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
cd ~/workspaces/db-perf-archive
t0=$(date +%s)
python3 $BIN/sidecar.py ~/bench-runs/dpa/runs $t0 $PORT $MEAS $S/side-$TAG > $S/side-$TAG.log 2>&1 &
sc=$!
echo "[$(ts)] $TAG: rep $CASE --binary spike, $RAMP s + $MEAS s" | tee -a $P
python3 harness/run.py $CASE --binary $SPIKE --reps 1 --rampup $RAMP --measure $MEAS --idle 0 --attempts 1 --max-quiet-wait 120 > $S/run-$TAG.log 2>&1; rc=$?
echo "[$(ts)] $TAG: harness exit $rc" | tee -a $P; tail -4 $S/run-$TAG.log | cut -c1-400 >> $P
if [ $rc -ne 0 ]; then kill $sc 2>/dev/null; echo "[$(ts)] $TAG: RUN FAILED" | tee -a $P; exit $rc; fi
wait $sc; echo "[$(ts)] $TAG: sidecar: $(cat $S/side-$TAG.log)" | tee -a $P
echo "[$(ts)] $TAG: RUN DONE" | tee -a $P
