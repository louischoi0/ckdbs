#!/bin/bash
# usage: suite.sh <label> - the Debug build of the r6 worktree and the pre-push hook's range of the suite
# (ctest -LE bs-nightly), at -j4. Writes $R/suite-<label>.log.
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r6
R=$HOME/bench-runs/g1797033636885
label=${1:-run}
echo "HEAD $(git -C $W rev-parse --short HEAD) dirty=$(git -C $W status --porcelain -- src include tests sim tools contrib CMakeLists.txt cmake | wc -l) $(date -u +%H:%M:%S)"
"$W/scripts/build.sh" > "$R/build_debug.log" 2>&1
rc=$?
echo "DEBUG BUILD rc=$rc $(date -u +%H:%M:%S)"
if [ $rc -ne 0 ]; then grep -E "error" "$R/build_debug.log" | head -20; exit $rc; fi
cd $W/build
ctest -j4 --output-on-failure -LE bs-nightly > $R/suite-$label.log 2>&1
echo "SUITE rc=$? $(date -u +%H:%M:%S)"
tail -60 $R/suite-$label.log | grep -E "tests passed|tests failed|Failed|Timeout|Not Run|\*\*\*|Total Test" | head -40
echo "skipped lines: $(grep -c '\*\*\*Skipped' $R/suite-$label.log)"
