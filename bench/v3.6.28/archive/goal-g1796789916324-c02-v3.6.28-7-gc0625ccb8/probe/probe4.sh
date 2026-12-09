#!/bin/bash
cd $HOME/bench-runs/g1796789916324/probe
echo "== $(date -u +%H:%M:%S) probe4, rested 45 s first; loadavg $(cut -d' ' -f1-3 /proc/loadavg)"
sleep 45
for round in 1 2 3 4; do
  for cfg in "16384 seq 0 6 P2.dat 0" "16384 direct 0 6 P2.dat 0" "16384 dsync 0 6 P2.dat 0"; do ./probe4 $cfg; sleep 3; done
done
for cfg in "16384 seq 0 6 P2.dat 1" "16384 direct 0 6 P2.dat 1" "4096 seq 0 6 P2.dat 0" "4096 direct 0 6 P2.dat 0"; do ./probe4 $cfg; sleep 3; done
