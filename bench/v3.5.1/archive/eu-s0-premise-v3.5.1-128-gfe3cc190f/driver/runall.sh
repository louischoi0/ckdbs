#!/bin/bash
B=$HOME/bench-runs/eu-s0
echo $$ > $B/runall.pid
while read tag bin cores cpus scen args; do
  [ -f $B/runs/$tag/rc ] && continue
  while pgrep -f "cc1plus|cmake --build|ctest|kds_tests|cargo build" >/dev/null; do echo "gate hold $tag" >> $B/status; sleep 5; done
  $B/cell.sh $tag $bin $cores $cpus $scen $args
done <<L
s0_c1 kds_server_spike 1 0-1 s0
s1_c1 kds_server_spike 1 0-1 s1 --set bars=10080
s2_c1 kds_server_spike 1 0-1 s2
s3_c1 kds_server_spike 1 0-1 s3 --set loans=10000 --set indexed=1
s4_c1 kds_server_spike 1 0-1 s4
s5_c1 kds_server_spike 1 0-1 s5 --set warehouses=2 --set terminals=4 --set seconds=30
s5_c4 kds_server_spike 4 0-3 s5 --set warehouses=2 --set terminals=4 --set seconds=30
s3_c4 kds_server_spike 4 0-3 s3 --set loans=10000 --set indexed=1
s2_c4 kds_server_spike 4 0-3 s2
s1_c4 kds_server_spike 4 0-3 s1 --set bars=10080
s4_c4 kds_server_spike 4 0-3 s4
s0_c4 kds_server_spike 4 0-3 s0
ov_P1 kds_server_plain 1 0-1 s5 --set warehouses=2 --set terminals=4 --set seconds=30
ov_S1 kds_server_spike 1 0-1 s5 --set warehouses=2 --set terminals=4 --set seconds=30
ov_P2 kds_server_plain 1 0-1 s5 --set warehouses=2 --set terminals=4 --set seconds=30
ov_S2 kds_server_spike 1 0-1 s5 --set warehouses=2 --set terminals=4 --set seconds=30
L
touch $B/all.done
