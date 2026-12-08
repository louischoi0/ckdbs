#!/bin/bash
# WAL-AF-003-S0: v3.6.22 (KDS-0025) against v3.6.23 (KDS-0027) at C02, interleaved, 3 reps each,
# cut to the 25-minute stage budget: ramp-up 60 s, window 120 s, idle 40 s, the device probe before each rep.
set -u
cd /home/ukjin/workspaces/db-perf-archive
D=~/bench-runs/dpa; O=~/bench-runs/wal-af-003/s0
echo "start $(date -u '+%F %T UTC')" > $O/status
sha256sum -c --quiet $D/bin/kds_server-v3.6.22-522fd8c4a.sha256 $D/bin/kds_server-v3.6.23-8272997da.sha256 || { echo "hash mismatch" >> $O/status; exit 1; }
python3 harness/run.py DBC02-KDS-0025 DBC02-KDS-0027 --reps 3 --rampup 60 --measure 120 --idle 40 --max-quiet-wait 0 > $O/run.log 2>&1
rc=$?
echo "end $(date -u '+%F %T UTC') rc=$rc" >> $O/status
exit $rc
