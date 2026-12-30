#!/bin/bash
cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-ae-001
D=$HOME/bench-runs/plan-ae-001/s3; A=bench/v3.7.9/archive/plan-ae-001-s1
date -u +'started %F %H:%M:%S UTC'; git describe --tags; sha256sum tools/plan_ae_001_s3.py
timeout 1200 python3 -X pycache_prefix=$D/pyc tools/plan_ae_001_s3.py $A/s1.json $A/topup.json --out $D/s3.json > $D/report.out 2> $D/err.out; echo "exit $?"
tail -3 $D/err.out
date -u +'finished %F %H:%M:%S UTC'
