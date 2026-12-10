#!/bin/bash
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r3
R=$HOME/bench-runs/g1796882317000
"$W/scripts/build.sh" > "$R/build_debug.log" 2>&1
echo "DEBUG BUILD rc=$? $(date -u +%H:%M:%S)"
grep -E "error" "$R/build_debug.log" | head -20
