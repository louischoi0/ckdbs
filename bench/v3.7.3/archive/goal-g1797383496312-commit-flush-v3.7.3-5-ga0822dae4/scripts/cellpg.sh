#!/bin/bash
# usage: cellpg.sh <label> <rampup> <measure> <idle>
R=$HOME/bench-runs/g1797383496312; cd $R/dpa
taskset -c 13 $R/tools/devsamp nvme0n1 2000 $(( $2 + $3 + $4 + 75 )) $R/dev/$1.txt & S=$!
python3 harness/run.py ${5:-DBC01}-PGS-17.12-AD --reps 1 --seed 0 --rampup $2 --measure $3 --attempts 2 --max-quiet-wait 60 --idle $4
d=$(command ls -d $R/dpa-runs/*-smoke | tail -1); echo "$1 PG $2+$3 idle=$4 $d" >> $R/cells.txt; kill $S 2>/dev/null
