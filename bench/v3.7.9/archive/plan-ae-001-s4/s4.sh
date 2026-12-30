#!/bin/bash
cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-ae-001
D=$HOME/bench-runs/plan-ae-001/s4; B=$HOME/bench-runs/plan-ae-001/s1/kds_server.bin
date -u +'started %F %H:%M:%S UTC'; git describe --tags; sha256sum $B tools/plan_ae_001_s4.py
cat /proc/loadavg; df -T $D | tail -1
timeout 900 python3 tools/plan_ae_001_s4.py --bin $B --workdir $D/run --out $D/$1.json --heartbeat $D/beat.txt $2 $3; echo "s4 exit $?"
cat /proc/loadavg; date -u +'finished %F %H:%M:%S UTC'
