#!/bin/bash
# WAL-AF-003-S2: checkpoint_backlog_pages arms 64, 128, 256, 64 at C02 on the S1 build, interleaved, 1 rep each,
# cut to the stage budget: ramp-up 60 s, window 120 s, idle 40 s, the device probe before each rep.
set -u
cd /home/ukjin/workspaces/db-perf-archive
D=~/bench-runs/dpa; O=~/bench-runs/wal-af-003/s2
echo "granted $(date -u '+%F %T UTC')" >> $O/status
(cd $D/bin && sha256sum -c --quiet kds_server-wal-af-003-s1-288e3b364.sha256) || { echo "hash mismatch" >> $O/status; exit 1; }
python3 harness/run.py DBC02-KDS-9064 DBC02-KDS-9128 DBC02-KDS-9256 DBC02-KDS-9065 --reps 1 --rampup 60 --measure 120 --idle 40 --max-quiet-wait 0 > $O/run.log 2>&1
rc=$?
echo "end $(date -u '+%F %T UTC') rc=$rc" >> $O/status
exit $rc
