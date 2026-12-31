#!/bin/bash
cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-ae-001
D=$HOME/bench-runs/plan-ae-001/s1
[ -s $D/smoke.json ] || { echo "no smoke result: not run"; exit 3; }
date -u +'started %F %H:%M:%S UTC'; git describe --tags; sha256sum $D/kds_server.bin tools/plan_ae_001_s1.py
cat /proc/loadavg; df -T $D | tail -1; pgrep -a -f "cc1plus|cmake --build|ctest"
timeout 1700 python3 tools/plan_ae_001_s1.py --bin $D/kds_server.bin --workdir $D/run --out $D/s1.json --heartbeat $D/beat.txt --budget-s 1150; echo "s1 exit $?"
cat /proc/loadavg; date -u +'finished %F %H:%M:%S UTC'
