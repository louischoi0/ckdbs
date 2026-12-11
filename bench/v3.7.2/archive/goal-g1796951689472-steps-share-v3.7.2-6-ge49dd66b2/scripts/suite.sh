#!/bin/bash
# The Debug build of the r4 worktree and the pre-push hook's range of the suite (ctest -LE bs-nightly), at -j4.
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r5
R=$HOME/bench-runs/g1796951689472
echo "HEAD $(git -C $W rev-parse --short HEAD) dirty=$(git -C $W status --porcelain -- src include tests CMakeLists.txt | wc -l) $(date -u +%H:%M:%S)"
"$W/scripts/build.sh" > "$R/build_debug.log" 2>&1
rc=$?
echo "DEBUG BUILD rc=$rc $(date -u +%H:%M:%S)"
if [ $rc -ne 0 ]; then grep -E "error" "$R/build_debug.log" | head -20; exit $rc; fi
cd $W/build
ctest -j4 --output-on-failure -LE bs-nightly > $R/suite.log 2>&1
echo "SUITE rc=$? $(date -u +%H:%M:%S)"
tail -60 $R/suite.log | grep -E "tests passed|tests failed|Failed|Timeout|Not Run|\*\*\*|Total Test" | head -40
echo "skipped lines: $(grep -c '\*\*\*Skipped' $R/suite.log)"
