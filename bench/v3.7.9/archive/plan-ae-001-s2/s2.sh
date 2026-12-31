#!/bin/bash
cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-ae-001
D=/home/ukjin/bench-runs/plan-ae-001/s2; S=/home/ukjin/bench-runs/plan-ae-001/s1/kds_server.bin
date -u +'started %F %H:%M:%S UTC'
if ! grep -q "smoke exit 0" $D/smoke.out; then
  timeout 600 python3 tools/plan_ae_001_s2.py --bin $S --workdir $D/run --out $D/smoke.json --only single-10k,pair-10k --block-s 0.005 || { echo "smoke failed: not run"; exit 3; }
fi
git describe --tags; sha256sum $S tools/plan_ae_001_s2.py
cat /proc/loadavg; df -T $D | tail -1; pgrep -a -f "cc1plus|cmake --build|ctest" | cut -c1-150
timeout 1300 python3 tools/plan_ae_001_s2.py --bin $S --workdir $D/run --out $D/s2.json --heartbeat $D/beat.txt --budget-s 600; echo "s2 exit $?"
cat /proc/loadavg; date -u +'finished %F %H:%M:%S UTC'
