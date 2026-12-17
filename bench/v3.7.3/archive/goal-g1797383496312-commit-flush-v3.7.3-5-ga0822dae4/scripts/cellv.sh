#!/bin/bash
# usage: cellv.sh <label> <case> <binary> <reflink> <rampup> <measure> <idle>; device sampler beside it
R=$HOME/bench-runs/g1797383496312; cd $R/dpa; export KDS_REFLINK=$4; mkdir -p $R/dev
taskset -c 13 $R/tools/devsamp nvme0n1 2000 $(( $5 + $6 + $7 + 75 )) $R/dev/$1.txt & S=$!
python3 harness/run.py $2 --binary $3 --reps 1 --seed 0 --rampup $5 --measure $6 --attempts 2 --max-quiet-wait 60 --idle $7
d=$(command ls -d $R/dpa-runs/*-smoke | tail -1); echo "$1 $2 $(basename $3) reflink=$4 $5+$6 idle=$7 $d" >> $R/cells.txt
kill $S 2>/dev/null
command ls $R/data/*/kds.db | xargs filefrag >> $R/cells.txt
