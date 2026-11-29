#!/bin/bash
# window 3: the control scenarios, three arms x three repetitions, arms rotated
B=$HOME/bench-runs/eu-close
echo $$ > $B/runall3.pid
run() {
  tag=$1; [ -f $B/runs/$tag/rc ] && return
  while pgrep -x "cc1plus|cmake|ninja|ctest|kds_tests|cargo" >/dev/null; do echo "gate hold $tag $(date -u +%T)" >> $B/status; sleep 5; done
  $B/drv/cell.sh "$@"
}
orders=("old new oldr" "new oldr old" "oldr old new")
for rep in 1 2 3; do
 set -- ${orders[$((rep-1))]}
 for arm in "$@"; do
  run cs0c1_${arm}_r$rep $arm 1 0-1 s0
  run cs2c1_${arm}_r$rep $arm 1 0-1 s2
  run cs3c1_${arm}_r$rep $arm 1 0-1 s3 --set loans=10000 --set indexed=1
  run cs4c1_${arm}_r$rep $arm 1 0-1 s4
 done
done
touch $B/all3.done
