#!/bin/sh
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip
cd $W
export SIM_BIN=$W/build-release/ckdbs-sim
export SIM_ARTIFACTS=/home/ukjin/bench-runs/wal-ab-001/h3/sim-artifacts.txt
date -u
s=$(date +%s)
scripts/sim.sh
rc=$?
echo "exit=$rc wall=$(( $(date +%s) - s )) s"
date -u
