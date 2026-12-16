#!/bin/bash
R=$HOME/bench-runs/g1797383496312; cd $R/dpa; rm -f $R/trace/*
taskset -c 13 $R/tools/devsamp nvme0n1 400 480 $R/trace/dev.txt &
python3 harness/run.py DBC01-KDS-v3.7.0-JA --binary $R/kds_server-traced --reps 1 --seed 0 --rampup 60 --measure 300 --attempts 1 --max-quiet-wait 60
kill %1
