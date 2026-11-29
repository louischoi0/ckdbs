#!/bin/bash
B=$HOME/bench-runs/pg-core-scaling
echo $$ > $B/runall.pid
for x in "P4c 4" "P8c 8"; do set -- $x; [ -f $B/runs/$1/rc ] && continue; $B/cell.sh $1 $2 8; done
touch $B/all.done
