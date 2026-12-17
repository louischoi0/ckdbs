#!/bin/bash
# the archive's cell (120 s + 600 s), reflink as the harness has it, traced, no idle: the degraded state's census
R=$HOME/bench-runs/g1797383496312; cd $R/dpa; rm -f $R/trace/*
taskset -c 13 $R/tools/devsamp nvme0n1 1000 830 $R/trace/dev.txt & S=$!
python3 harness/run.py DBC01-KDS-v3.7.0-JA --binary $R/kds_server-traced --reps 1 --seed 0 --rampup 120 --measure 600 --attempts 1 --max-quiet-wait 60
d=$(command ls -d $R/dpa-runs/*-smoke | tail -1); echo "long-A DBC01 traced 120+600 $d" >> $R/cells.txt; kill $S
