#!/bin/bash
# Stage 2: (a) the degraded-device probe: the probe's own data writer at 400 MiB/s asked (64 MiB a fdatasync) for 20 s,
# then f/w against d/w alternating, 6 s each, no idle; (b) device-gated C01 cells, 60 s + 180 s, one rep each, stock
# driver: GA (baseline), GF (writeback + 60 s period), GB (writeback). No cell starts after LIMIT.
R=$HOME/bench-runs/g1796863950772
LIMIT=$(date -u -d '2026-12-10 02:03:00' +%s)
cd $R/probe
echo "DEGRADED PROBE START $(date -u +%H:%M:%S)"
./fua work f s 20 400 16384 800 8192
./fua work f n 3 30 16384 800
for i in 1 2 3; do ./fua work f w 6 30 16384 800 128; ./fua work d w 6 30 16384 800 128; done
./fua work f s 6 30 16384 800 128
./fua work d n 3 30 16384 800
./fua work f n 3 30 16384 800
echo "DEGRADED PROBE END $(date -u +%H:%M:%S)"
cd $R/dpa
for c in GA GF GB; do
  if [ $(( $(date +%s) + 330 )) -gt $LIMIT ]; then echo "CELL $c NOT STARTED: past the limit $(date -u +%H:%M:%S)"; continue; fi
  $R/gate.sh 240
  echo "CELL $c START $(date -u +%H:%M:%S)"
  python3 harness/run.py DBC01-KDS-v3.7.0-$c --reps 1 --idle 0 --rampup 60 --measure 180 --attempts 2 --max-quiet-wait 60
  echo "CELL $c rc=$? END $(date -u +%H:%M:%S)"
done
echo "STAGE2 DONE $(date -u +%H:%M:%S)"
