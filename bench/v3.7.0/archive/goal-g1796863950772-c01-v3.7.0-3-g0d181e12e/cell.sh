#!/bin/bash
# usage: cell.sh <case id>... - device-gated cells, 60 s + 180 s, one rep each, stock driver (DEV-GATED, this run's gate).
R=$HOME/bench-runs/g1796863950772
cd $R/dpa
for c in "$@"; do
  $R/gate.sh 240
  echo "CELL $c START $(date -u +%H:%M:%S)"
  python3 harness/run.py $c --reps 1 --idle 0 --rampup 60 --measure 180 --attempts 2 --max-quiet-wait 60
  echo "CELL $c rc=$? END $(date -u +%H:%M:%S)"
done
echo "CELLS DONE $(date -u +%H:%M:%S)"
