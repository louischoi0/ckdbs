#!/bin/bash
# Probe batch 3 (after the device gate): the log syncer (f, and d) beside a segment roll's two device loads -
# z: a 64 MiB body built (zeros, fsync) every 3 s; r: a 64 MiB uncached read every 3 s. 12 s each, 10 s idle between.
R=$HOME/bench-runs/g1796863950772
$R/gate.sh 200
cd $R/probe
echo "PROBE3 START $(date -u +%H:%M:%S)"
for cfg in "f z" "d z" "f r" "d r" "f n"; do
  sleep 10
  ./fua work $cfg 12 30 16384 800 2>&1
done
echo "PROBE3 END $(date -u +%H:%M:%S)"
