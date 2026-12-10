#!/bin/bash
# usage: build.sh <targets...> - configures (once) and builds build-release of the r3 worktree.
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r3
R=$HOME/bench-runs/g1796882317000
if [ ! -f "$W/build-release/CMakeCache.txt" ]; then
  cmake -S "$W" -B "$W/build-release" -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket > "$R/cmake.log" 2>&1 || { echo "cmake failed"; exit 1; }
fi
cmake --build "$W/build-release" -j20 --target "$@" 2>&1 | tail -25
echo "BUILD rc=${PIPESTATUS[0]} $(date -u +%H:%M:%S)"
