#!/bin/bash
O=~/bench-runs/audit-002/42-concurrency; export SHIM=1; R="X='durability = relaxed'"; G="X='durability = group'"
cd "$(dirname "$0")"
./batch.sh $O/b9.txt "$R python3 s42_slot.py 2 40 1 btree 35" "$G python3 s42_slot.py 4 40 2 heap 35" "KB=build $G python3 s42_slot.py 4 40 3 btree 35" "$R python3 s42_slot.py 1 30 4 btree 35"
