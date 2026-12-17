#!/bin/bash
# the release server, then the debug suite tree
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r9; R=$HOME/bench-runs/g1797481023701; cd $W
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket > $R/cmake.log 2>&1 && cmake --build build-release -j20 --target kds_server > $R/build-rel.log 2>&1 || { echo "release build failed"; tail -20 $R/build-rel.log; exit 1; }
cp $(find build-release -name kds_server -type f -perm -u+x | head -1) $R/kds_server-$1; sha256sum $R/kds_server-$1
