#!/bin/bash
# The archive's own method (C02: 120 s + 600 s), from a private copy of its harness at c52b168.
# Five cells, to fit the 80-minute budget of a close (bypass claim C1 for 6 cells was denied):
#   PG  ZA  ZD  |  ZD  ZA      (ZA = goal run 1's composite with this run's two settings at their defaults,
#                               ZD = ZA + wal_pool_bodies 16 + wal_update_delta on)
# PostgreSQL is read once here, beside the archive's own three reps of the same case.
cd $HOME/bench-runs/g1796799834719/dpa
date -u '+START1 %H:%M:%S'
python3 harness/run.py DBC02-PGS-17.12-AD DBC02-KDS-v3.6.28-ZA DBC02-KDS-v3.6.28-ZD --reps 1 --idle 60
echo "RUN1 rc=$? $(date -u +%H:%M:%S)"
python3 harness/run.py DBC02-KDS-v3.6.28-ZD DBC02-KDS-v3.6.28-ZA --reps 1 --idle 60
echo "RUN2 rc=$? $(date -u +%H:%M:%S)"
