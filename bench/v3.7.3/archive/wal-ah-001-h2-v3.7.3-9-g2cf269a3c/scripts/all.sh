#!/bin/bash
# The whole plan, one lock a rep group. C01: arms A (base f76f3c381), B (fe8b7a228 at its defaults), T (fe8b7a228 with
# the volume tick off, uncommitted probe build), each arm once in each position. C02: A and B crossed.
R=$HOME/bench-runs/g1797039999921
A=$R/kds_server-A; B=$R/kds_server-B; T=$R/kds_server-T
C1=DBC01-KDS-v3.7.0-JA; C2=DBC02-KDS-v3.7.0-JA
L() { lab=$1; shift; $R/locked.sh measure $lab $R/cell.sh "$@" >> $R/stage.log 2>&1; }
L c01-r1 0 $C1 A $A $C1 B $B $C1 T $T
L c01-r2 1 $C1 B $B $C1 T $T $C1 A $A
L c01-r3 2 $C1 T $T $C1 A $A $C1 B $B
L c02-r1 0 $C2 A $A $C2 B $B
L c02-r2 1 $C2 B $B $C2 A $A
L c02-r3 2 $C2 A $A $C2 B $B
echo "ALL DONE $(date -u +%H:%M:%S)" >> $R/stage.log
