#!/bin/bash
# SCHED-AA-002-S3 (from run_s1.sh; arms: A off, B `yield`). SCHED-AA-002-S1 (from run_s2.sh): one C02 rep of the S1 spike binary, arms S1_ARM_A/S1_ARM_B (sidecar_s1.py) on KDS-0019's settings (S0's cell), DEV-GATED, its measured
# window cut into windows whose arm the sidecar switches (sidecar_s1.py: ABBA BAAB ...).
# Usage: S1_ARM_A=<flags> S1_ARM_B=<flags> run_s3.sh <tag> <rampup s> <measure s> <window s> <gate: 1|0>. Run under `mlock measure -- run_s3.sh ...`.
# A measurement of another session in flight (an `oltpc run`; such a session may hold no mlock) is waited out first.
set -u
: "${S1_ARM_A?}" "${S1_ARM_B?}"
TAG=$1; RAMP=$2; MEAS=$3; WIN=$4; GATE=$5
S=~/bench-runs/sched-aa-002/s3; BIN=~/bench-runs/sched-aa-002/bin; S1B=$S/bin; P=$S/progress
SPIKE=${SPIKE:-$S/bin/kds_server-s3}; PORT=15629; CASE=DBC02-KDS-0019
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
rm -f ~/bench-runs/sched-aa-002/s0/p5.on ~/bench-runs/sched-aa-002/s1/ask.on $S/yield.on
cd ~/workspaces/db-perf-archive
t0=$(date +%s)
# SCHED-AA-002-S0: the sidecar is pinned to CPU 13 in every rep (the server has 0-7, the driver 8-11, the collector 12)
PIN="taskset -c 13"
$PIN python3 $S1B/sidecar_s3.py ~/bench-runs/dpa/runs $t0 $PORT $MEAS $WIN $S/side-$TAG $SPIKE > $S/side-$TAG.log 2>&1 &
sc=$!
echo "[$(ts)] $TAG: rep $CASE --binary s3 (A=$S1_ARM_A, B=$S1_ARM_B), $RAMP s + $MEAS s, windows of $WIN s" | tee -a $P
python3 harness/run.py $CASE --binary $SPIKE --reps 1 --rampup $RAMP --measure $MEAS --idle 0 --attempts 1 --max-quiet-wait 120 > $S/run-$TAG.log 2>&1; rc=$?
echo "[$(ts)] $TAG: harness exit $rc" | tee -a $P; tail -4 $S/run-$TAG.log | cut -c1-400 >> $P
if [ $rc -ne 0 ]; then kill $sc 2>/dev/null; rm -f ~/bench-runs/sched-aa-002/s0/p5.on ~/bench-runs/sched-aa-002/s1/ask.on $S/yield.on; echo "[$(ts)] $TAG: RUN FAILED" | tee -a $P; exit $rc; fi
wait $sc; echo "[$(ts)] $TAG: sidecar: $(cat $S/side-$TAG.log)" | tee -a $P
rm -f ~/bench-runs/sched-aa-002/s0/p5.on ~/bench-runs/sched-aa-002/s1/ask.on $S/yield.on
echo "[$(ts)] $TAG: RUN DONE" | tee -a $P
