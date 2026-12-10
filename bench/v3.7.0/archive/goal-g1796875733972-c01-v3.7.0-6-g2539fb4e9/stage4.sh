#!/bin/bash
# Stage 4: one more relaxed cell (HR) with a flat CPU profile of the server taken inside its window (perf record,
# 999 Hz, 25 s, from 150 s after the cell's start). The cell's throughput is not a reading: perf runs beside it.
R=$HOME/bench-runs/g1796875733972
cd $R/dpa
$R/gate.sh 180
echo "CELL $1 START $(date -u +%H:%M:%S)"
python3 harness/run.py $1 --reps 1 --idle 0 --rampup 60 --measure 180 --attempts 1 --max-quiet-wait 60 &
cell=$!
sleep 150
pids=$(pgrep -d, -f "bench-runs/g1796875733972/bin/kds_server")
echo "PERF pids=$pids $(date -u +%H:%M:%S)"
perf record -F 999 -o $R/perf-$1.data -p "$pids" -- sleep 25 > $R/perf-$1.log 2>&1
echo "PERF rc=$? $(date -u +%H:%M:%S)"
wait $cell
echo "CELL $1 rc=$? END $(date -u +%H:%M:%S)"
echo "CELLS DONE $(date -u +%H:%M:%S)"
