#!/bin/bash
# The sync-gap build and its cells: release build, Debug build and the writer/config cells under the build lock.
R=$HOME/bench-runs/g1796789916324
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796789189035-r1
cd $W
$R/locked.sh build release-gap cmake --build build-release --target kds_server -j16 > $R/build-release3.log 2>&1
echo "BUILD rc=$?" >> $R/build-release3.log
cp build-release/kds_server $R/bin/kds_server_gap
$R/locked.sh build debug-gap cmake --build build -j24 > $R/debug-build2.log 2>&1
echo "BUILD rc=$?" >> $R/debug-build2.log
$R/locked.sh build gap-cells ctest --test-dir build -R 'WalWriter|ConfigFile|ExpeditorConfig' -j4 --output-on-failure > $R/gap-cells.log 2>&1
echo "CELLS rc=$?" >> $R/gap-cells.log
