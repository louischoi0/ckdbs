#!/bin/bash
O=~/bench-runs/audit-002/42-concurrency
cd "$(dirname "$0")"
./batch.sh $O/b4.txt "python3 s42_ast.py 2 40 1 btree 6" "python3 s42_ast.py 4 40 2 heap 6" "N=5000 FR=160 X='durability = relaxed' python3 s42_bank.py 2 60 11 btree 0 move" "N=5000 FR=160 X='durability = relaxed' python3 s42_bank.py 4 60 12 heap 0 move" "X='durability = strict' python3 s42_cas.py 4 30 13 btree 2" "SYNC=1 X='durability = group' python3 s42_ast.py 4 40 14 btree 6" "python3 s42_ast.py 1 30 15 btree 6" "KB=build python3 s42_ast.py 2 50 16 heap 6" "python3 s42_uni.py 2 40 17 btree 3" "python3 s42_ddl.py 2 30 18 heap 5 alter" "X='durability = strict' python3 s42_uni.py 4 40 19 btree 3"
