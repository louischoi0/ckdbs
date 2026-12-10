#!/bin/bash
# usage: cell.sh <case id> <A|B> [<case id> <A|B>]... - device-gated cells, 60 s + 180 s, one rep each.
R2=$HOME/bench-runs/g1796875733972; R=$HOME/bench-runs/g1796882317000
cd $R2/dpa
while [ $# -ge 2 ]; do
  c=$1; b=$2; shift 2
  $R2/gate.sh 240
  echo "CELL $c $b START $(date -u +%H:%M:%S)"
  python3 harness/run.py $c --binary $R/kds_server-$b --reps 1 --idle 0 --rampup 60 --measure 180 --attempts 2 --max-quiet-wait 60
  rc=$?
  d=$(command ls -d $R2/dpa-runs/*-smoke | tail -1)
  echo "CELL $c $b rc=$rc END $(date -u +%H:%M:%S) dir=$d"
  echo "$c $b $d" >> $R/cells.txt
done
echo "CELLS DONE $(date -u +%H:%M:%S)"
