#!/bin/bash
# the C04 pair at 120+300 s on kernel 7.3.10
R=$HOME/bench-runs/g1798104032323; cd $R
run(){ echo "$(date -u +%H:%M:%S) $1" >> $R/chain.log; $R/locked.sh measure $1 $R/cell4.sh $1 $2 "$3" $4 > $R/$1.log 2>&1; sleep 60; }
run CS-C4 DBC04-KDS-v3.7.0-JI $R/kds_server-E 0
run AS-C4 DBC04-KDS-v3.7.0-JI $R/kds_server-A 0
echo done > $R/chain8.done
