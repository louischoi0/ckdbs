#!/bin/bash
# The operator's deciding measurement (instruction of 2026-12-09, about 09:47 UTC): stock driver both sides, archive
# method 120 s + 600 s, order PG KDS PG KDS (alternating, so that a fourth cell the clock refuses leaves PG KDS PG), one harness run a cell. KDS = SD (leaf_division_cut run, wal_sync_gap_us 800,
# wal_pool_bodies 16, wal_update_delta on; binary kds_server_fix = the tree of 04b8ccef0). A cell starts only if it
# can end by 10:50:00 UTC (the Submission must be pushed before the run's end at 11:03 UTC). The lock was held by
# another session's build from 09:49:07 UTC, before this script got it.
cd $HOME/bench-runs/g1796799834719/dpa
LIMIT=$(date -u -d '2026-12-09 10:50:00' +%s)
n=0
for c in DBC02-PGS-17.12-AD DBC02-KDS-v3.6.28-SD DBC02-PGS-17.12-AD DBC02-KDS-v3.6.28-SD; do
  n=$((n+1))
  if [ $(( $(date +%s) + 800 )) -gt $LIMIT ]; then echo "CELL $n $c NOT STARTED: cannot end by 10:50 UTC $(date -u +%H:%M:%S)"; continue; fi
  echo "CELL $n $c START $(date -u +%H:%M:%S)"
  python3 harness/run.py $c --reps 1 --idle 30
  echo "CELL $n $c rc=$? END $(date -u +%H:%M:%S)"
done
echo "DECISIVE DONE $(date -u +%H:%M:%S)"
