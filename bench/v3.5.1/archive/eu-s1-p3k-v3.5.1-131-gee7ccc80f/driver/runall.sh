#!/bin/bash
B=$HOME/bench-runs/eu-s1
echo $$ > $B/runall.pid
S5="--set warehouses=2 --set terminals=4 --set seconds=30"
for rep in 1 2 3; do
 for cellspec in "s5c1 1 0-1 s5 $S5" "s5c4 4 0-3 s5 $S5" "s1c1 1 0-1 s1 --set bars=10080"; do
  set -- $cellspec; cn=$1; shift
  for arm in old new off; do
   tag=${cn}_${arm}_r$rep
   [ -f $B/runs/$tag/rc ] && continue
   while pgrep -x "cc1plus|cmake|ninja|ctest|kds_tests|cargo" >/dev/null; do echo "gate hold $tag" >> $B/status; sleep 5; done
   $B/drv/cell.sh $tag $arm "$@"
  done
 done
done
touch $B/all.done
