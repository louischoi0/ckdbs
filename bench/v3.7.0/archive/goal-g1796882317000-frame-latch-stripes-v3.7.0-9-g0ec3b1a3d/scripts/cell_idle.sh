#!/bin/bash
# usage: cell_idle.sh <idle s> <case id> <A|B> [<case id> <A|B>]... - cells of 60 s + 180 s with <idle s> of idle after the base is restored (no gate before the restore).
R2=$HOME/bench-runs/g1796875733972; R=$HOME/bench-runs/g1796882317000
idle=$1; shift
cd $R2/dpa
while [ $# -ge 2 ]; do
  c=$1; b=$2; shift 2
  echo "CELL $c $b START $(date -u +%H:%M:%S) idle=$idle"
  python3 harness/run.py $c --binary $R/kds_server-$b --reps 1 --idle $idle --rampup 60 --measure 180 --attempts 2 --max-quiet-wait 60
  rc=$?
  d=$(command ls -d $R2/dpa-runs/*-smoke | tail -1)
  echo "CELL $c $b rc=$rc END $(date -u +%H:%M:%S) dir=$d"
  echo "$c $b $d" >> $R/cells_idle.txt
done
echo "CELLS DONE $(date -u +%H:%M:%S)"
