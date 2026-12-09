#!/bin/bash
# TMPL-AB-001-S1: the head's bind and CHECK split, in-server counters. $1 = arms, $2 = n.
R=/home/ukjin/bench-runs/tmpl-ab-001
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-tmpl-ab-001
mkdir -p $R/run-s1 $R/out-s1${3:-}
date -u '+%s run start' >> $R/measure-s1.time
cat /proc/loadavg >> $R/measure-s1.time
python3 $W/tools/tmpl_ab_001_s0_premise.py run --bin $R/bin-copy/kds_server_spike_s1 --run-dir $R/run-s1 --out $R/out-s1${3:-} --arms $1 --n $2 --heartbeat $R/run-s1/heartbeat > $R/run-s1.log 2>&1
echo "exit $?" >> $R/run-s1.log
date -u '+%s run end' >> $R/measure-s1.time
cat /proc/loadavg >> $R/measure-s1.time
