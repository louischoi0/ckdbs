#!/bin/bash
# After batch5: the release binary of the final tree, then the decisive gap pairs with it; then Debug build, cells, suite.
R=$HOME/bench-runs/g1796789916324
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796789189035-r1
cd $R
until grep -q "^EXIT" batch5.out 2>/dev/null; do sleep 5; done
until grep -q "^CELLS rc" gap-cells.log 2>/dev/null; do sleep 2; done
cd $W
$R/locked.sh build release-gap2 cmake --build build-release --target kds_server -j16 > $R/build-release4.log 2>&1
echo "BUILD rc=$?" >> $R/build-release4.log
cp build-release/kds_server $R/bin/kds_server_gap2
cd $R
sed -i 's#bin/kds_server_gap"#bin/kds_server_gap2"#' arms.json
./locked.sh measure batch6 bash -c 'python3 run.py run --arms g0,g4 --rep 6 --rampup 30 --measure 120 --idle 45; python3 run.py run --arms g4,g0 --rep 7 --rampup 30 --measure 120 --idle 45' > batch6.out 2>&1
echo "EXIT $?" >> batch6.out
cd $W
$R/locked.sh build debug-gap2 cmake --build build -j24 > $R/debug-build3.log 2>&1
echo "BUILD rc=$?" >> $R/debug-build3.log
$R/locked.sh build suite2 ctest --test-dir build -LE bs-nightly -j4 --output-on-failure > $R/suite2.log 2>&1
echo "SUITE rc=$?" >> $R/suite2.log
