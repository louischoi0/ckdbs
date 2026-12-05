#!/bin/bash
# WAL-AD-002-S1: one interleaved pair cut to the 25 min budget (Q4 (a)): KDS-0015 (5 s) then KDS-0016 (30 s),
# each gated (DEV-GATED: 90 s idle + lone-syncer probe >= 73,332), 240 s ramp-up + 240 s window, seed 1 (driver seed 2)
# in both arms; ASH read at each window's end by the sidecar (R5). Harness unpublished.
set -u
S=~/bench-runs/wal-ad-002/s1; mkdir -p $S; P=$S/progress
ts(){ date -u '+%F %T UTC'; }
echo "[$(ts)] lock acquired" | tee -a $P
cd ~/workspaces/db-perf-archive
for arm in "0015 15625" "0016 15626"; do
  set -- $arm; id=$1; port=$2
  echo "[$(ts)] gate before KDS-$id" | tee -a $P
  ~/bench-runs/wal-ad-002/bin/gate.sh $S/probe.log || { echo "[$(ts)] gate before KDS-$id not admitted" | tee -a $P; exit 2; }
  tail -1 $S/probe.log >> $P
  t0=$(date +%s)
  python3 ~/bench-runs/wal-ad-002/bin/ash_sidecar.py ~/bench-runs/dpa/runs $t0 $port 240 $S/ash-KDS-$id > $S/ash-KDS-$id.log 2>&1 &
  sc=$!
  echo "[$(ts)] rep DBC-C02-ICR-KDS-$id 240 s + 240 s" | tee -a $P
  python3 harness/run.py DBC-C02-ICR-KDS-$id --reps 1 --rampup 240 --measure 240 --idle 0 --attempts 1 > $S/run-KDS-$id.log 2>&1; rc=$?
  echo "[$(ts)] KDS-$id exit $rc" | tee -a $P; tail -3 $S/run-KDS-$id.log >> $P
  wait $sc; echo "[$(ts)] ash sidecar: $(cat $S/ash-KDS-$id.log)" | tee -a $P
  [ $rc -eq 0 ] || exit $rc
done
echo "[$(ts)] S1 RUN DONE" | tee -a $P
