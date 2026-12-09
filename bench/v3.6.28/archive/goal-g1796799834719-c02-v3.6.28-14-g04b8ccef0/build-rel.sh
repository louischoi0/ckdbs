#!/bin/bash
# Release build of this worktree's kds_server; $1 = name of the binary copy under bin/.
R=$HOME/bench-runs/g1796799834719
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796789189035-r2
cd $W
if [ ! -f build-release/CMakeCache.txt ]; then cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release > $R/cmake-rel.log 2>&1; fi
$R/locked.sh build "rel-$1" cmake --build build-release --target kds_server -j16 > $R/build-$1.log 2>&1
rc=$?; echo "BUILD rc=$rc $(date -u +%H:%M:%S)" >> $R/build-$1.log
[ $rc = 0 ] && cp build-release/kds_server $R/bin/kds_server_$1
exit $rc
