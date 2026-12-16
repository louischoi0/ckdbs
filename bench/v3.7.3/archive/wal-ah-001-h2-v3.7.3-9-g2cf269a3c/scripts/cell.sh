#!/bin/bash
# usage: cell.sh <seed> <case id> <arm label> <binary path> [<case id> <arm> <binary>]...
# The archive's method per cell: 120 s ramp-up + 600 s measured (the scenario's own values, given explicitly),
# one rep an invocation so arms can be crossed, no idle, the harness's own 2 s device probe in host_load.json.
# The driver's seed is <seed> + 1 (run.py: seed + rep), so pass k-1 for the k-th rep of every arm.
R=$HOME/bench-runs/g1797039999921
seed=$1; shift
cd $R/dpa || exit 2
while [ $# -ge 3 ]; do
  c=$1; arm=$2; bin=$3; shift 3
  if [ ! -x "$bin" ]; then echo "CELL $c $arm: no executable at $bin" >&2; exit 2; fi
  before=$(command ls -d $R/dpa-runs/*-smoke 2>/dev/null | tail -1)
  echo "CELL $c $arm START $(date -u +%H:%M:%S) seed=$seed binary=$bin"
  python3 harness/run.py $c --binary "$bin" --reps 1 --seed $seed --rampup 120 --measure 600 --attempts 2 --max-quiet-wait 60
  rc=$?
  d=$(command ls -d $R/dpa-runs/*-smoke 2>/dev/null | tail -1)
  if [ "$d" = "$before" ]; then d=none; fi
  echo "CELL $c $arm rc=$rc END $(date -u +%H:%M:%S) dir=$d"
  echo "$c $arm $d" >> $R/cells.txt
done
echo "CELLS DONE $(date -u +%H:%M:%S)"
