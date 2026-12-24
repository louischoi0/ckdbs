#!/bin/bash
# C01 3 pairs, C02 2 pairs, arms crossed; PostgreSQL C01 once. 60 s rest between cells.
R=$HOME/bench-runs/g1798075849017; cd $R
run(){ echo "$(date -u +%H:%M:%S) $1" >> $R/chain.log; $R/locked.sh measure $1 $R/cell2.sh $1 $2 $3 $4 > $R/$1.log 2>&1; sleep 60; }
A=$R/kds_server-A; B=$R/kds_server-B; C1=DBC01-KDS-v3.7.0-JI; C2=DBC02-KDS-v3.7.0-JI
run A1-C1 $C1 $A 0
run B1-C1 $C1 $B 0
run B2-C1 $C1 $B 1
run A2-C1 $C1 $A 1
run A3-C1 $C1 $A 2
run B3-C1 $C1 $B 2
run P1-C1 DBC01-PGS-17.12-AD "" 0
run B4-C2 $C2 $B 0
run A4-C2 $C2 $A 0
run A5-C2 $C2 $A 1
run B5-C2 $C2 $B 1
echo done > $R/chain.done
