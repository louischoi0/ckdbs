#!/bin/bash
# BTREE-AB-001 close: one interleaved pair, A = KDS-0015 (opening commit b11d63b7a), B = KDS-0017 (closing commit
# 93b80f164, unlink_emptied_leaves + pass_emptied_leaves on). Each gated (DEV-GATED: 90 s idle + lone-syncer probe
# >= 73,332), the scenario's own 120 s ramp-up + 600 s window (no --rampup/--measure), seed 1 (driver seed 2);
# ASH, sys.settings and sys.meta read at each window's end by the sidecar; sys.meta's retire_* polled every 60 s.
# Run under `mlock measure -- run_close.sh`. Harness unpublished.
set -u
S=~/bench-runs/btree-ab-001/run; mkdir -p $S; P=$S/progress; BIN=~/bench-runs/btree-ab-001/rig
ts(){ date -u '+%F %T UTC'; }
echo "[$(ts)] lock acquired" | tee -a $P
cd ~/workspaces/db-perf-archive
OLTPC=~/workspaces/db-perf-archive/harness/oltpc/target/release/oltpc
for arm in "0015 15625" "0017 15627"; do
  set -- $arm; id=$1; port=$2
  echo "[$(ts)] gate before KDS-$id" | tee -a $P
  $BIN/gate.sh $S/probe.log || { echo "[$(ts)] gate before KDS-$id not admitted" | tee -a $P; exit 2; }
  tail -1 $S/probe.log >> $P
  t0=$(date +%s)
  python3 $BIN/ash_sidecar.py ~/bench-runs/dpa/runs $t0 $port 600 $S/ash-KDS-$id > $S/ash-KDS-$id.log 2>&1 &
  sc=$!
  ( sleep 100; while true; do echo "== $(ts)" >> $S/meta-poll-KDS-$id.txt; $OLTPC sql --engine kds --conn 127.0.0.1:$port:2 --q "SELECT * FROM sys.meta" 2>&1 | grep -i "retire\|checkpoint" >> $S/meta-poll-KDS-$id.txt; sleep 60; done ) &
  pl=$!
  echo "[$(ts)] rep DBC-C02-ICR-KDS-$id 120 s + 600 s" | tee -a $P
  python3 harness/run.py DBC-C02-ICR-KDS-$id --reps 1 --idle 0 --attempts 1 > $S/run-KDS-$id.log 2>&1; rc=$?
  kill $pl 2>/dev/null
  echo "[$(ts)] KDS-$id exit $rc" | tee -a $P; tail -3 $S/run-KDS-$id.log >> $P
  wait $sc; echo "[$(ts)] ash sidecar: $(cat $S/ash-KDS-$id.log)" | tee -a $P
  [ $rc -eq 0 ] || exit $rc
done
echo "[$(ts)] CLOSE RUN DONE" | tee -a $P
