#!/bin/bash
# After batch 1: the reviewed tree's Release binary, then the Debug build and the full suite (the hook's range).
R=$HOME/bench-runs/g1796799834719
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796789189035-r2
$R/build-rel.sh pool2
cd $W
if [ ! -f build/CMakeCache.txt ]; then cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug > $R/cmake-debug.log 2>&1; fi
$R/locked.sh build debug1 cmake --build build -j24 > $R/debug-build1.log 2>&1
echo "BUILD rc=$? $(date -u +%H:%M:%S)" >> $R/debug-build1.log
$R/locked.sh build suite1 ctest --test-dir build -LE bs-nightly -j4 --output-on-failure > $R/suite1.log 2>&1
echo "SUITE rc=$? $(date -u +%H:%M:%S)" >> $R/suite1.log
