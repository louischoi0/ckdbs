#!/bin/bash
# the crossed windows: A = dev fcfd9af48, C = this run's build, P = PostgreSQL 17.12
R=$HOME/bench-runs/g1798104032323; cd $R
while ! test -f $R/chain1.done; do sleep 5; done
run(){ echo "$(date -u +%H:%M:%S) $1" >> $R/chain.log; $R/locked.sh measure $1 $R/cell2.sh $1 $2 "$3" $4 > $R/$1.log 2>&1; sleep 60; }
K=DBC01-KDS-v3.7.0-JI; P=DBC01-PGS-17.12-AD
run C1-C1 $K $R/kds_server-C 0; run A1-C1 $K $R/kds_server-A 0; run P1-C1 $P "" 0
run A2-C1 $K $R/kds_server-A 1; run C2-C1 $K $R/kds_server-C 1
run C1-C3 DBC03-KDS-v3.7.0-JN $R/kds_server-C 0
run A1-C2 DBC02-KDS-v3.7.0-JI $R/kds_server-A 0; run P1-C2 DBC02-PGS-17.12-AD "" 0; run C1-C2 DBC02-KDS-v3.7.0-JI $R/kds_server-C 0
run C3-C1 $K $R/kds_server-C 2; run A3-C1 $K $R/kds_server-A 2
run C1-C4 DBC04-KDS-v3.7.0-JI $R/kds_server-C 0
echo done > $R/chain2.done
