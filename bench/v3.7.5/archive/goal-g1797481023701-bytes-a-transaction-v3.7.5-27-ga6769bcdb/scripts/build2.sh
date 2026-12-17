#!/bin/bash
R=$HOME/bench-runs/g1797481023701; W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r9
cd $R/src-A && cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket > $R/cmakeA.log 2>&1 && cmake --build build-release -j20 --target kds_server > $R/build-A.log 2>&1 || { tail -20 $R/build-A.log; exit 1; }
cp $(find build-release -name kds_server -type f -perm -u+x | head -1) $R/kds_server-A
$R/build.sh B || exit 1
cd $W && cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug > $R/cmakeD.log 2>&1 && cmake --build build -j20 > $R/build-D.log 2>&1 || { grep -m20 "error" $R/build-D.log; exit 1; }
ctest --test-dir build -R "FetchImage|UndoLog|RedoHeal" -j 8 2>&1 | tail -12
sha256sum $R/kds_server-*
