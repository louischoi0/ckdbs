#!/bin/bash
O=~/bench-runs/audit-002/42-concurrency; export SHIM=1; R="X='durability = relaxed'"; G="X='durability = group'"; T="X='durability = strict'"
cd "$(dirname "$0")"
./batch.sh $O/b7.txt "$R python3 s42_own.py 2 40 1 btree 13" "$T python3 s42_own.py 4 40 2 heap 13" "$G python3 s42_own.py 4 40 3 btree 13" "$R python3 s42_own.py 1 30 4 btree 13" "KB=build $G python3 s42_own.py 4 40 5 btree 13" "KB=build $R python3 s42_own.py 2 40 6 heap 13" "N=3000 $R python3 s42_own.py 4 50 7 btree 13" "$G python3 s42_ast.py 4 40 51 btree 46" "$R python3 s42_ast.py 2 40 52 btree 46"
