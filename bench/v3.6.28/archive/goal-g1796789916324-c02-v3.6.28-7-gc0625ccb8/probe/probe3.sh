#!/bin/bash
cd $HOME/bench-runs/g1796789916324/probe
echo "== $(date -u +%H:%M:%S) probe3, rested 45 s first; loadavg $(cut -d' ' -f1-3 /proc/loadavg)"
sleep 45
./probe3 16384 seq 0 1 P2.dat 2 > /dev/null   # makes D2.dat once
sleep 20
for cfg in "16384 seq 0 6 P2.dat 0" "16384 seq 50 6 P2.dat 0" "16384 seq 100 6 P2.dat 0" "16384 seq 200 6 P2.dat 0" "16384 seq 400 6 P2.dat 0" "16384 seq 0 6 P2.dat 1" "16384 seq 100 6 P2.dat 1" "16384 seq 200 6 P2.dat 1" "16384 seq 400 6 P2.dat 1" "32768 seq 200 6 P2.dat 1" "16384 seq 0 6 P2.dat 0"; do ./probe3 $cfg; sleep 4; done
