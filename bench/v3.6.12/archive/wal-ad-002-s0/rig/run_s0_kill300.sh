#!/bin/bash
# WAL-AD-002-S0 re-run of H3 after review: kill -9 at 300 s of load (past one 8-core rotation of 240 s at 30 s).
set -u
S=~/bench-runs/wal-ad-002/s0; P=$S/progress
ts(){ date -u '+%F %T UTC'; }
echo "[$(ts)] kill300: lock acquired; gate 3" | tee -a $P
~/bench-runs/wal-ad-002/bin/gate.sh $S/probe.log || { echo "[$(ts)] gate 3 not admitted" | tee -a $P; exit 2; }
python3 ~/bench-runs/wal-ad-002/bin/kill_mount.py KDS-0016 $S/kill300 300 >> $P 2>&1; rc=$?
echo "[$(ts)] kill300 exit $rc; KILL300 DONE" | tee -a $P
exit $rc
