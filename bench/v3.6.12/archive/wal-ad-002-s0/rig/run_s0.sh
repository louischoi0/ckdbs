#!/bin/bash
# WAL-AD-002-S0: gate, one 30 s smoke rep (45 s + 210 s) on KDS-0016, gate, kill -9 under load at 30 s, mount timed.
set -u
S=~/bench-runs/wal-ad-002/s0; mkdir -p $S; P=$S/progress
ts(){ date -u '+%F %T UTC'; }
echo "[$(ts)] lock acquired; gate 1" | tee -a $P
~/bench-runs/wal-ad-002/bin/gate.sh $S/probe.log || { echo "[$(ts)] gate 1 not admitted" | tee -a $P; exit 2; }
echo "[$(ts)] smoke DBC-C02-ICR-KDS-0016 45 s + 210 s" | tee -a $P
cd ~/workspaces/db-perf-archive
python3 harness/run.py DBC-C02-ICR-KDS-0016 --reps 1 --rampup 45 --measure 210 --idle 90 --attempts 2 > $S/smoke.log 2>&1; rc=$?
echo "[$(ts)] smoke exit $rc" | tee -a $P; tail -4 $S/smoke.log >> $P; [ $rc -eq 0 ] || exit $rc
echo "[$(ts)] gate 2" | tee -a $P
~/bench-runs/wal-ad-002/bin/gate.sh $S/probe.log || { echo "[$(ts)] gate 2 not admitted" | tee -a $P; exit 2; }
echo "[$(ts)] kill -9 under load, KDS-0016" | tee -a $P
python3 ~/bench-runs/wal-ad-002/bin/kill_mount.py KDS-0016 $S/kill 115 >> $P 2>&1; rc=$?
echo "[$(ts)] kill_mount exit $rc; S0 RUN DONE" | tee -a $P
exit $rc
