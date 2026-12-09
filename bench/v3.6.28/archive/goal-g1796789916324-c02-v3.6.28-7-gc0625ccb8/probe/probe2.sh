#!/bin/bash
cd $HOME/bench-runs/g1796789916324/probe
echo "== $(date -u +%H:%M:%S) probe2, rested 60 s first; loadavg $(cut -d' ' -f1-3 /proc/loadavg)"
sleep 60
for cfg in "4096 seq 0" "16384 seq 0" "65536 seq 0" "4096 same 0" "4096 seq 300" "16384 seq 300" "4096 seq 0"; do ./probe2 $cfg 8 P2.dat; sleep 5; done
