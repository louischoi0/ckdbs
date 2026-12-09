#!/bin/bash
# The delta record under the whole suite. Pass 1: the stream's flag forced on (a temporary edit of the member's
# initial value, reverted below), so every UPDATE of every test logs kind 45 where it is shorter and every redo,
# crash and backup cell reads it. Pass 2: the tree as committed (flag off by default).
R=$HOME/bench-runs/g1796799834719
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796789189035-r2
cd $W
sed -i 's|std::atomic<bool> update_delta_{false};  // `SetUpdateDelta`|std::atomic<bool> update_delta_{true};  // `SetUpdateDelta` FORCED-ON-FOR-SUITE|' include/kds/wal/stream.hpp
sed -i 's|    expeditor->wal_->stream()->SetUpdateDelta(expeditor->config_.wal_update_delta);|    if (expeditor->config_.wal_update_delta) expeditor->wal_->stream()->SetUpdateDelta(true);  // FORCED-ON-FOR-SUITE|' src/server/expeditor.cpp
grep -c "FORCED-ON-FOR-SUITE" include/kds/wal/stream.hpp src/server/expeditor.cpp > $R/suite2-forced.txt
$R/locked.sh build debug-on cmake --build build -j24 > $R/debug-build-on.log 2>&1
echo "BUILD rc=$? $(date -u +%H:%M:%S)" >> $R/debug-build-on.log
$R/locked.sh build suite-on ctest --test-dir build -LE bs-nightly -j4 --output-on-failure > $R/suite-on.log 2>&1
echo "SUITE rc=$? $(date -u +%H:%M:%S)" >> $R/suite-on.log
sed -i 's|std::atomic<bool> update_delta_{true};  // `SetUpdateDelta` FORCED-ON-FOR-SUITE|std::atomic<bool> update_delta_{false};  // `SetUpdateDelta`|' include/kds/wal/stream.hpp
sed -i 's|    if (expeditor->config_.wal_update_delta) expeditor->wal_->stream()->SetUpdateDelta(true);  // FORCED-ON-FOR-SUITE|    expeditor->wal_->stream()->SetUpdateDelta(expeditor->config_.wal_update_delta);|' src/server/expeditor.cpp
grep -c "FORCED-ON-FOR-SUITE" include/kds/wal/stream.hpp src/server/expeditor.cpp >> $R/suite2-forced.txt
$R/locked.sh build debug-off cmake --build build -j24 > $R/debug-build-off.log 2>&1
echo "BUILD rc=$? $(date -u +%H:%M:%S)" >> $R/debug-build-off.log
$R/locked.sh build suite-off ctest --test-dir build -LE bs-nightly -j4 --output-on-failure > $R/suite-off.log 2>&1
echo "SUITE rc=$? $(date -u +%H:%M:%S)" >> $R/suite-off.log
