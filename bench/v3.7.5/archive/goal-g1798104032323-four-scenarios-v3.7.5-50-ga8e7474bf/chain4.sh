#!/bin/bash
# the crossed cells left: E = a8e7474bf clean (functions as C), A = dev fcfd9af48, P = PostgreSQL 17.12
R=$HOME/bench-runs/g1798104032323; cd $R
run(){ echo "$(date -u +%H:%M:%S) $1" >> $R/chain.log; $R/locked.sh measure $1 $R/cell2.sh $1 $2 "$3" $4 > $R/$1.log 2>&1; sleep 60; }
K=DBC01-KDS-v3.7.0-JI; P=DBC01-PGS-17.12-AD; K2=DBC02-KDS-v3.7.0-JI; A=$R/kds_server-A; E=$R/kds_server-E
run P1-C1 $P "" 0; run A2-C1 $K $A 1; run C2-C1 $K $E 1
run C1-C2 $K2 $E 0; run P1-C2 DBC02-PGS-17.12-AD "" 0; run A1-C2 $K2 $A 0
run C1-C3 DBC03-KDS-v3.7.0-JN $E 0; run C1-C4 DBC04-KDS-v3.7.0-JI $E 0
echo done > $R/chain4.done
