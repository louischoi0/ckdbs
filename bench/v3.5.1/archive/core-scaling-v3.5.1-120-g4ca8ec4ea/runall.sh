#!/bin/bash
B=$HOME/bench-runs/core-scaling
echo $$ > $B/runall.pid
# tag cores cpus terminals
while read tag cores cpus term; do
  [ -f $B/runs/$tag/rc ] && continue
  while pgrep -f "cc1plus|cmake --build|ctest|kds_tests|cargo build" >/dev/null; do echo "gate hold $tag" >> $B/status; sleep 5; done
  $B/cell.sh $tag $cores $cpus $term 40 8
done <<L
A2 2 0-1 4
A4 4 0-3 8
A8 8 0-7 16
A16 16 0-15 32
B2 2 0-1 32
B4 4 0-3 32
B8 8 0-7 32
B16r 16 0-15 32
L
touch $B/all.done
