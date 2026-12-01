#!/bin/bash
B=$HOME/bench-runs/core-scaling/sync
python3 -I $B/threadcpu.py "sync/runs/rA16/" $B/runs/rA16/status.cell $B/rA16.threadcpu.json &
$B/cell2.sh rA16 16 0-15 8 40 8 relaxed
touch $B/run2.done
