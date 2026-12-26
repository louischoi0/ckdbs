#!/bin/bash
# first reading: C03 pair, then C04 pair; K = dev at fcfd9af48
R=$HOME/bench-runs/g1798104032323; cd $R; A=$R/kds_server-A
run(){ echo "$(date -u +%H:%M:%S) $1" >> $R/chain.log; $R/locked.sh measure $1 $R/cell2.sh $1 $2 "$3" $4 > $R/$1.log 2>&1; sleep 60; }
run K1-C3 DBC03-KDS-v3.7.0-JN $A 0
run P1-C3 DBC03-PGS-17.12-AD "" 0
run P1-C4 DBC04-PGS-17.12-AD "" 0
run K1-C4 DBC04-KDS-v3.7.0-JI $A 0
echo done > $R/chain1.done
