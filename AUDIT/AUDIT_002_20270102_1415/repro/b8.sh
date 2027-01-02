#!/bin/bash
O=~/bench-runs/audit-002/42-concurrency; export SHIM=1; R="X='durability = relaxed'"; G="X='durability = group'"; T="X='durability = strict'"
cd "$(dirname "$0")"
./batch.sh $O/b8.txt "$R python3 s42_slot.py 2 30 1 btree 15" "$G python3 s42_slot.py 4 30 2 heap 15" "N=20000 FR=400 $R python3 s42_bank.py 2 70 11 btree 0 move" "N=20000 FR=400 $G python3 s42_bank.py 4 70 12 heap 0 move" "N=6000 FR=400 $G python3 s42_spill.py 4 50 2 heap 24" "N=6000 FR=400 $T python3 s42_spill.py 2 50 3 btree 24" "SHIM=1 python3 s42_oldview.py 4" "python3 s42_oldview.py 1" "$R python3 s42_ddl.py 2 30 8 btree 5 alter"  "N=8000 FR=400 $G python3 s42_uni.py 4 30 61 btree 3"
