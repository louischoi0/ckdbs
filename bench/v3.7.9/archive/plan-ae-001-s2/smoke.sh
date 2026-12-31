#!/bin/bash
cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-plan-ae-001
S=/home/ukjin/bench-runs/plan-ae-001/s1/kds_server.bin
date -u +'smoke started %T'
timeout 600 python3 tools/plan_ae_001_s2.py --bin $S --workdir /home/ukjin/bench-runs/plan-ae-001/s2/run --out /home/ukjin/bench-runs/plan-ae-001/s2/smoke.json --only single-10k,pair-10k --block-s 0.005; echo "smoke exit $?"
timeout 600 python3 tools/plan_ae_001_s2.py --bin $S --workdir /home/ukjin/bench-runs/plan-ae-001/s2/run --out /home/ukjin/bench-runs/plan-ae-001/s2/capture.json --capture; echo "capture exit $?"
date -u +'smoke ended %T'
