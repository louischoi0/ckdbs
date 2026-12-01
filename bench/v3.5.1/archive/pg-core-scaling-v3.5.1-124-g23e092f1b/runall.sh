#!/bin/bash
B=$HOME/bench-runs/pg-core-scaling
echo $$ > $B/runall.pid
while read tag term; do
  [ -f $B/runs/$tag/rc ] && continue
  [ -f $B/stop ] && break
  while pgrep -f "cc1plus|cmake --build|ctest|kds_tests|cargo build" >/dev/null; do echo "gate hold $tag" >> $B/status; sleep 5; done
  $B/cell.sh $tag $term 8
done <<L
P4 4
P8 8
P16 16
P32 32
P4b 4
P8b 8
P16b 16
P32b 32
L
touch $B/all.done
