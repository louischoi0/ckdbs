#!/bin/bash
# After batch4, all under the build lock: the crash-recovery check of the run cut, the Debug build, the new cells, the full suite.
R=$HOME/bench-runs/g1796789916324
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796789189035-r1
cd $R
until grep -q "^EXIT" batch4.out 2>/dev/null; do sleep 5; done
./locked.sh build crash-e1 python3 run.py crash --arms e1 --measure 40 > crash.out 2>&1
cd $W
$R/locked.sh build debug-build scripts/build.sh > $R/debug-build.log 2>&1
echo "BUILD rc=$?" >> $R/debug-build.log
$R/locked.sh build new-cells ctest --test-dir build -R 'BtreeTest|ConfigFile' -j4 --output-on-failure > $R/new-cells.log 2>&1
echo "CELLS rc=$?" >> $R/new-cells.log
$R/locked.sh build suite ctest --test-dir build -LE bs-nightly -j4 --output-on-failure > $R/suite.log 2>&1
echo "SUITE rc=$?" >> $R/suite.log
