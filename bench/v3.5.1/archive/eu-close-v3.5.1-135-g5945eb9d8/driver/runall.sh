#!/bin/bash
B=$HOME/bench-runs/eu-close
echo $$ > $B/runall.pid
S5="--set warehouses=2 --set terminals=4 --set seconds=30"
S1="--set bars=10080"
run() { # tag arm cores cpus scen args...
  tag=$1; [ -f $B/runs/$tag/rc ] && return
  while pgrep -x "cc1plus|cmake|ninja|ctest|kds_tests|cargo" >/dev/null; do echo "gate hold $tag $(date -u +%T)" >> $B/status; sleep 5; done
  $B/drv/cell.sh "$@"
}
for rep in 1 2 3; do
 for arm in old new; do run s5c1_${arm}_r$rep $arm 1 0-1 s5 $S5; done
 for arm in new old; do run s5c4_${arm}_r$rep $arm 4 0-3 s5 $S5; done
 for arm in old new; do run s1c1_${arm}_r$rep $arm 1 0-1 s1 $S1; done
 for arm in new old; do run s1c4_${arm}_r$rep $arm 4 0-3 s1 $S1; done
done
for arm in old new; do
 run s0c1_${arm}_r1 $arm 1 0-1 s0
 run s2c1_${arm}_r1 $arm 1 0-1 s2
 run s3c1_${arm}_r1 $arm 1 0-1 s3 --set loans=10000 --set indexed=1
 run s4c1_${arm}_r1 $arm 1 0-1 s4
done
touch $B/all.done
