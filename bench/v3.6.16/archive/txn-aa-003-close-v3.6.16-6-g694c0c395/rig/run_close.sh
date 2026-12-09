#!/bin/bash
# TXN-AA-003 close: one rep an arm, interleaved A, B, C. A = KDS-0018 (opening 88c62d407), B = KDS-0020
# (closing 0dc3059d0, reclaim_skip_ids = 64), C = KDS-0019 (closing, reclaim_skip_ids = 0, the overhead arm).
# Each gated (DEV-GATED: 90 s idle + lone-syncer probe >= 73,332), 240 s ramp-up + 240 s window (cut, as WAL-AD-002-S1),
# seed 1 (driver seed 2); ASH and sys.meta read at each window's end by the sidecar; sys.meta's horizon/window
# tallies polled every 60 s. Run under `mlock measure -- run_close.sh`. Harness unpublished.
set -u
S=~/bench-runs/txn-aa-003/run; mkdir -p $S; P=$S/progress; BIN=~/bench-runs/txn-aa-003/rig
ts(){ date -u '+%F %T UTC'; }
echo "[$(ts)] lock acquired" | tee -a $P
cd ~/workspaces/db-perf-archive
OLTPC=~/workspaces/db-perf-archive/harness/oltpc/target/release/oltpc
ARMS=("${@:-0018 15628}"); [ $# -gt 0 ] || ARMS=("0018 15628" "0020 15630" "0019 15629")
for arm in "${ARMS[@]}"; do
  set -- $arm; id=$1; port=$2
  echo "[$(ts)] gate before KDS-$id" | tee -a $P
  $BIN/gate.sh $S/probe.log || { echo "[$(ts)] gate before KDS-$id not admitted" | tee -a $P; exit 2; }
  tail -1 $S/probe.log >> $P
  t0=$(date +%s)
  python3 $BIN/ash_sidecar.py ~/bench-runs/dpa/runs $t0 $port 240 $S/ash-KDS-$id > $S/ash-KDS-$id.log 2>&1 &
  sc=$!
  ( sleep 100; while true; do echo "== $(ts)" >> $S/meta-poll-KDS-$id.txt; $OLTPC sql --engine kds --conn 127.0.0.1:$port:2 --q "SELECT * FROM sys.meta" 2>&1 | grep -i "horizon\|window\|commits" >> $S/meta-poll-KDS-$id.txt; sleep 60; done ) &
  pl=$!
  echo "[$(ts)] rep DBC-C02-ICR-KDS-$id 240 s + 240 s" | tee -a $P
  python3 harness/run.py DBC-C02-ICR-KDS-$id --reps 1 --rampup 240 --measure 240 --idle 0 --attempts 1 > $S/run-KDS-$id.log 2>&1; rc=$?
  kill $pl 2>/dev/null
  echo "[$(ts)] KDS-$id exit $rc" | tee -a $P; tail -3 $S/run-KDS-$id.log >> $P
  wait $sc; echo "[$(ts)] ash sidecar: $(cat $S/ash-KDS-$id.log)" | tee -a $P
  [ $rc -eq 0 ] || exit $rc
done
echo "[$(ts)] CLOSE RUN DONE" | tee -a $P
