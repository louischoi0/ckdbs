#!/bin/sh
R=/home/ukjin/bench-runs/wal-ab-001
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip
(cmake -S $W -B $W/build-release -DCMAKE_BUILD_TYPE=Release && cmake --build $W/build-release -j10 --target kds_server ckdbs-sim) > $R/h3/buildB.log 2>&1 &
pb=$!
(cmake -S $R/srcA -B $R/srcA/build-release -DCMAKE_BUILD_TYPE=Release && cmake --build $R/srcA/build-release -j10 --target kds_server) > $R/h3/buildA.log 2>&1 &
pa=$!
wait $pb; echo B=$?
wait $pa; echo A=$?
