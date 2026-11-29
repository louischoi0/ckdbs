#!/bin/bash
B=$HOME/bench-runs/core-scaling
echo $$ > $B/runall2.pid
# tag cores cpus terminals
while read tag cores cpus term; do
  [ -f $B/runs/$tag/rc ] && continue
  while pgrep -f "cc1plus|cmake --build|ctest|kds_tests|cargo build" >/dev/null; do echo "gate hold $tag" >> $B/status; sleep 5; done
  $B/cell.sh $tag $cores $cpus $term 40 8
done <<L
A8b 8 0-7 16
A16b 16 0-15 32
B2b 2 0-1 32
B4b 4 0-3 32
B8b 8 0-7 32
B16b 16 0-15 32
L
touch $B/all2.done
