#!/bin/bash
# batch.sh <outfile> <cmd> ... : each command under mlock with its own time limit
export PYTHONDONTWRITEBYTECODE=1
out=$1; shift; : > "$out"
for c in "$@"; do echo "=== $c" >> "$out"; /home/ukjin/workspaces/orchestration/bin/mlock build -- timeout -k 5 280 bash -c "$c" >> "$out" 2>&1; echo "rc=$?" >> "$out"; done
