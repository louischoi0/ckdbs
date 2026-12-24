#!/bin/bash
# corpus.sh <sim binary> <seeds> [extra args]: the churn, after-runs and random cuts, 16 at a time, one line each
B=$1; N=$2; X=$3
gen(){ for c in 2 3 4 6; do for t in 0 40; do for a in "--no-assertion" ""; do
 echo "--cores $c --sessions $((c*2)) --txns 6 --holder-think $t $a --churn $X"
 for k in 1 2 3; do echo "--cores $c --sessions $((c*2)) --txns 8 --holder-think $t $a --after-runs $k $X"; done
 echo "--cores $c --sessions $((c*2)) --txns 12 --holder-think $t $a $X"
done; done; done; }
gen | xargs -P 16 -d '\n' -I{} bash -c 'o=$(timeout 900 '$B' --seed 1 --seeds '$N' {} --mount-cores 0 --quiet 2>&1 | tail -2 | cut -c1-420); echo "[{}] $o"'
