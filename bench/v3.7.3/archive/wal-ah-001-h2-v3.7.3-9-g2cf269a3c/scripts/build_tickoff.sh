#!/bin/bash
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r7
R=$HOME/bench-runs/g1797039999921
cmake -S "$W" -B "$W/build-release" -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket > "$R/cmake.log" 2>&1 || { echo "cmake failed"; exit 1; }
cmake --build "$W/build-release" -j20 --target kds_server 2>&1 | tail -5
rc=${PIPESTATUS[0]}
echo "BUILD rc=$rc $(date -u +%H:%M:%S)"
[ "$rc" = 0 ] && cp "$(find "$W/build-release" -name kds_server -type f -perm -u+x | head -1)" "$R/kds_server-T" && sha256sum $R/kds_server-T
exit $rc
