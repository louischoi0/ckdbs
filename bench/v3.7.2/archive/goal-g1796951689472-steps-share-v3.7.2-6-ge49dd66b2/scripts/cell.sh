#!/bin/bash
# usage: cell.sh <idle s> <case id> <arm label> <binary path> [<case id> <arm> <binary>]...
# One harness cell a triple: 60 s ramp-up + 180 s measured, one rep, <idle s> of idle after the base is restored
# (run.py --idle), the harness copy at $R/dpa, run directories under $R/dpa-runs. Appends "<case> <arm> <run dir>"
# to $R/cells.txt. No device gate here: the harness's own 2 s probe is recorded in each rep's host_load.json.
R=$HOME/bench-runs/g1796951689472
if [ $# -lt 4 ] || [ $(( ($# - 1) % 3 )) -ne 0 ]; then
  echo "usage: cell.sh <idle s> <case id> <arm label> <binary path> [<case id> <arm> <binary>]..." >&2; exit 2
fi
idle=$1; shift
cd $R/dpa || exit 2
while [ $# -ge 3 ]; do
  c=$1; arm=$2; bin=$3; shift 3
  if [ ! -x "$bin" ]; then echo "CELL $c $arm: no executable at $bin" >&2; exit 2; fi
  before=$(command ls -d $R/dpa-runs/*-smoke 2>/dev/null | tail -1)
  echo "CELL $c $arm START $(date -u +%H:%M:%S) idle=$idle binary=$bin"
  python3 harness/run.py $c --binary "$bin" --reps 1 --idle $idle --rampup 60 --measure 180 --attempts 2 --max-quiet-wait 60
  rc=$?
  d=$(command ls -d $R/dpa-runs/*-smoke 2>/dev/null | tail -1)
  if [ "$d" = "$before" ]; then d=none; fi
  echo "CELL $c $arm rc=$rc END $(date -u +%H:%M:%S) dir=$d"
  echo "$c $arm $d" >> $R/cells.txt
done
echo "CELLS DONE $(date -u +%H:%M:%S)"
