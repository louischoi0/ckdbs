#!/bin/bash
B=$HOME/bench-runs/eu-close2
echo $$ > $B/runall.pid
S5="--set warehouses=2 --set terminals=4 --set seconds=30"
S1="--set bars=10080"
run() {
  tag=$1; [ -f $B/runs/$tag/rc ] && return
  while pgrep -x "cc1plus|cmake|ninja|ctest|kds_tests|cargo" >/dev/null; do echo "gate hold $tag $(date -u +%T)" >> $B/status; sleep 5; done
  $B/drv/cell.sh "$@"
}
orders=("old new oldr" "new oldr old" "oldr old new")
for rep in 1 2 3; do
 set -- ${orders[$((rep-1))]}
 for arm in "$@"; do run bs5c1_${arm}_r$rep $arm 1 0-1 s5 $S5; done
 for arm in "$@"; do run bs5c4_${arm}_r$rep $arm 4 0-3 s5 $S5; done
 for arm in "$@"; do run bs1c1_${arm}_r$rep $arm 1 0-1 s1 $S1; done
 for arm in "$@"; do run bs1c4_${arm}_r$rep $arm 4 0-3 s1 $S1; done
 if [ $rep -le 2 ]; then
 for arm in "$@"; do
  run cs0c1_${arm}_r$rep $arm 1 0-1 s0
  run cs2c1_${arm}_r$rep $arm 1 0-1 s2
  run cs3c1_${arm}_r$rep $arm 1 0-1 s3 --set loans=10000 --set indexed=1
  run cs4c1_${arm}_r$rep $arm 1 0-1 s4
 done
 fi
done
touch $B/all.done
