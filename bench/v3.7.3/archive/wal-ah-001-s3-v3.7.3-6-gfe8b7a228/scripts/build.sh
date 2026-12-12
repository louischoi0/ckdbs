#!/bin/bash
# usage: build.sh <copy-suffix|-> <targets...> - configures (once) and builds build-release of the r6 worktree;
# with a suffix other than "-", copies kds_server to $R/kds_server-<suffix>.
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r6
R=$HOME/bench-runs/g1797033636885
sfx=$1; shift
if [ ! -f "$W/build-release/CMakeCache.txt" ]; then
  cmake -S "$W" -B "$W/build-release" -DCMAKE_BUILD_TYPE=Release -DKDS_EXTENSIONS=bucket > "$R/cmake.log" 2>&1 || { echo "cmake failed"; exit 1; }
fi
cmake --build "$W/build-release" -j20 --target "$@" 2>&1 | tail -15
rc=${PIPESTATUS[0]}
echo "BUILD rc=$rc $(date -u +%H:%M:%S)"
if [ "$rc" = 0 ] && [ "$sfx" != "-" ]; then
  cp "$(find "$W/build-release" -name kds_server -type f -perm -u+x | head -1)" "$R/kds_server-$sfx" && echo "copied kds_server-$sfx $(git -C "$W" rev-parse --short HEAD)"
fi
exit $rc
