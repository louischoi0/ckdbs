#!/bin/bash
# The gap/reclaim fix: Debug build, its test, the suite, the Release binary, the kill -9 check, then the stock-driver pair.
R=$HOME/bench-runs/g1796799834719
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796789189035-r2
cd $W
$R/locked.sh build debug-fix cmake --build build -j24 > $R/debug-build-fix.log 2>&1
echo "BUILD rc=$? $(date -u +%H:%M:%S)" >> $R/debug-build-fix.log
ctest --test-dir build -R 'WalWriter\..*(Gap|Reclaim)' --output-on-failure > $R/gap-test.log 2>&1
echo "GAPTEST rc=$? $(date -u +%H:%M:%S)" >> $R/gap-test.log
$R/locked.sh build suite-fix ctest --test-dir build -LE bs-nightly -j4 --output-on-failure > $R/suite-fix.log 2>&1
echo "SUITE rc=$? $(date -u +%H:%M:%S)" >> $R/suite-fix.log
cp build/Testing/Temporary/LastTest.log $R/LastTest-fix.log
git diff HEAD -- src include tests | sha256sum > $R/suite-fix.diffsum
$R/build-rel.sh fix
cd $R
./locked.sh build crash-g800 python3 run.py crash --arms g800 --measure 40 > crash-g800.out 2>&1
echo "CRASH rc=$? $(date -u +%H:%M:%S)" >> crash-g800.out
./locked.sh measure dpa-stock ./dpa-stock.sh > dpa-stock.log 2>&1
echo "CHAIN DONE $(date -u +%H:%M:%S)" >> progress.txt
