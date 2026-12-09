#!/bin/bash
# The final tree's release binary (the build may already be running: this waits behind it and finds nothing to do),
# the decisive gap cells with it, then the Debug build and the full suite.
R=$HOME/bench-runs/g1796789916324
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796789189035-r1
cd $W
$R/locked.sh build release-gap2b cmake --build build-release --target kds_server -j16 > $R/build-release5.log 2>&1
echo "BUILD rc=$?" >> $R/build-release5.log
cp build-release/kds_server $R/bin/kds_server_gap2
cd $R
./locked.sh measure batch6 bash -c 'python3 run.py run --arms g0,g8,g16 --rep 6 --rampup 30 --measure 120 --idle 45; python3 run.py run --arms g16,g8,g0 --rep 7 --rampup 30 --measure 120 --idle 45' > batch6.out 2>&1
echo "EXIT $?" >> batch6.out
cd $W
$R/locked.sh build debug-gap2 cmake --build build -j24 > $R/debug-build3.log 2>&1
echo "BUILD rc=$?" >> $R/debug-build3.log
$R/locked.sh build suite2 ctest --test-dir build -LE bs-nightly -j4 --output-on-failure > $R/suite2.log 2>&1
echo "SUITE rc=$?" >> $R/suite2.log
