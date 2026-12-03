#!/bin/bash
cd /home/ukjin/bench-runs/wal-ab-001/s4/run
args=""
for t in c1-a1 c1-b c1-a2 c2-a1 c2-b c2-a2 c4-a1 c4-b c4-a2 c8-a1 c8-b c8-a2 c4s-a c4s-b c4r-a c4r-b; do
  args="$args cell:$t:$t.dev.jsonl"
done
python3 -I /home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip/bench/v3.6.2/archive/ge/devsumm.py $args
