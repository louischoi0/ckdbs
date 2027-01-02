#!/bin/bash
# go.sh <out> <args of h43_torture.py...>: one run under mlock, its output to a file
o=$HOME/bench-runs/audit-002/43-reclaim-crash/$1; shift
cd "$(dirname "$0")"
/home/ukjin/workspaces/orchestration/bin/mlock build -- timeout -k 5 280 python3 h43_torture.py "$@" > $o 2>&1
echo "exit $?" >> $o
