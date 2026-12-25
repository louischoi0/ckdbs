#!/bin/bash
# usage: cell2.sh <label> <case-config> <binary> [seed]; 120+600 s, one rep, the device sampled every 2 ms, the log directory's files (inode, size, name) listed every 2 s
R=$HOME/bench-runs/g1798104032323; cd $R/dpa
taskset -c 13 $R/tools/devsamp nvme0n1 2000 800 $R/dev/$1.txt & S=$!
( while :; do echo "T $(date +%s.%N)"; find $R/data -type f ! -name kds.db -printf '%i %s %f\n' 2>/dev/null; sleep 2; done > $R/watch/$1.txt ) & W=$!
echo "CELL $1 START $(date -u +%H:%M:%S)"
python3 harness/run.py $2 ${3:+--binary $3} --reps 1 --seed ${4:-0} --rampup 120 --measure 300 --attempts 1 --max-quiet-wait 60
d=$(command ls -d $R/dpa-runs/*-smoke 2>/dev/null | tail -1); echo "$1 $2 $(basename ${3:-none}) $d" >> $R/cells.txt
kill $S $W 2>/dev/null; echo "CELL $1 END $(date -u +%H:%M:%S) $d"
