#!/bin/bash
O=~/bench-runs/audit-002/42-concurrency; export SHIM=1; R="X='durability = relaxed'"; G="X='durability = group'"; T="X='durability = strict'"
cd "$(dirname "$0")"
./batch.sh $O/b6.txt "CAB=1 $R python3 s42_uni.py 2 40 31 btree 23" "CAB=1 $G python3 s42_uni.py 4 40 32 heap 23" "$G python3 s42_cas.py 2 30 33 btree 22" "$G python3 s42_cas.py 4 30 34 heap 22" "N=400 FR=200 $G python3 s42_spill.py 4 40 2 heap 24" "N=400 FR=200 $T python3 s42_spill.py 4 40 3 btree 24" "CAB=1 KB=build $T python3 s42_uni.py 4 50 35 btree 23" "$R python3 s42_spill.py 1 30 4 btree 24" "KB=build $R python3 s42_spill.py 2 40 5 heap 24"
