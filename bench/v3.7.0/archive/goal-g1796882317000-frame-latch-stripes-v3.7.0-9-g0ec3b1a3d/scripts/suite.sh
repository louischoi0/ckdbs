#!/bin/bash
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r3
R=$HOME/bench-runs/g1796882317000
cd $W/build
ctest -j4 --output-on-failure -LE bs-nightly > $R/suite.log 2>&1
echo "SUITE rc=$? $(date -u +%H:%M:%S)"
tail -40 $R/suite.log | grep -E "tests passed|tests failed|Failed|Timeout|Not Run|\*\*\*|Total Test" | head -40
grep -c "Skipped\|\*\*\*Skipped" $R/suite.log
