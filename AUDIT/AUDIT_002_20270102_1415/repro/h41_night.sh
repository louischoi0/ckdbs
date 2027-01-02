#!/bin/bash
# the long runs, each under its own build lock
cd "$(dirname "$0")"; M=/home/ukjin/workspaces/orchestration/bin/mlock; O=$HOME/bench-runs/audit-002/41-differential
$M build -- sh -c "DMLP=0.5 CRASH=0.02 ./h41_batch.sh 190 150 cr 41 42 43 44"
$M build -- ./h41_batch.sh 190 400 m 51 52 53 54
$M build -- sh -c "for i in 3 4 5 6; do timeout 290 python3 h41_big.py \$i 170 12000 > $O/big-\$i.txt 2>&1 & done; wait"
$M build -- sh -c "DMLP=0.5 CRASH=0.02 KB=build ./h41_batch.sh 190 100 cr 45 46 47 48"
$M build -- sh -c "CORES=3 ./h41_batch.sh 190 200 m 55 56 57 58"
