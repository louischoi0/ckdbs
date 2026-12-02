#!/bin/bash
# run.sh: interleaved A/B (A=base, B=close); progress in $R/progress; last run of each shape with ASH.
R=$HOME/bench-runs/fz/ab; P=$R/progress; C=$R/scripts/cell.sh
echo "start $(date -u +%T)" >> $P
# order: shape cores, then A B pairs; the last pair of a shape collects ASH
seq=(
 "c4-a1 base 4 0" "c4-b1 close 4 0" "c4-b2 close 4 0" "c4-a2 base 4 0" "c4-a3 base 4 1" "c4-b3 close 4 1"
 "c1-a1 base 1 0" "c1-b1 close 1 0" "c1-b2 close 1 0" "c1-a2 base 1 0" "c1-a3 base 1 1" "c1-b3 close 1 1")
for s in "${seq[@]}"; do set -- $s
  echo "cell $1 $(date -u +%T)" >> $P
  $C $R/cells $1 $R/bin-$2 $3 32 8 group 30 $4
  echo "end $1 $(date -u +%T) $(cat $R/cells/$1/rc)" >> $P
done
echo "done $(date -u +%T)" >> $P
