#!/bin/bash
# Stock-driver cells, 120 s + 480 s, one rep each (screening): SA (the four goal settings at their defaults) then SD
# (the four set). A third cell SH (SD + checkpoint_interval_ms 30000, wal_pool_bodies 32) runs only if the file
# sh-approved exists when the pair ends: it is past one stage's 25-minute budget and needs an approved bypass claim.
cd $HOME/bench-runs/g1796799834719/dpa
date -u '+START %H:%M:%S'
python3 harness/run.py DBC02-KDS-v3.6.28-SA DBC02-KDS-v3.6.28-SD --reps 1 --idle 60 --rampup 120 --measure 480
echo "RUN rc=$? $(date -u +%H:%M:%S)"
if [ -f ../sh-approved ]; then
  python3 harness/run.py DBC02-KDS-v3.6.28-SH --reps 1 --idle 60 --rampup 120 --measure 480
  echo "RUN-SH rc=$? $(date -u +%H:%M:%S)"
else
  echo "SH not run: no approved claim $(date -u +%H:%M:%S)"
fi
