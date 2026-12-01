#!/bin/bash
B=$HOME/bench-runs/core-scaling/sync
echo $$ > $B/runall.pid
while read tag cores cpus term dur; do
  [ -f $B/runs/$tag/done ] && continue
  while pgrep -f "cc1plus|cmake --build|ctest|kds_tests" >/dev/null; do echo "gate hold $tag" >> $B/status; sleep 5; done
  $B/cell2.sh $tag $cores $cpus $term 40 8 $dur
done <<L


gB16 16 0-15 32 group
gB16 16 0-15 32 group
rA4 4 0-3 8 relaxed
rB4 4 0-3 32 relaxed
rB16 16 0-15 32 relaxed
sB16 16 0-15 32 strict
L
touch $B/all.done
