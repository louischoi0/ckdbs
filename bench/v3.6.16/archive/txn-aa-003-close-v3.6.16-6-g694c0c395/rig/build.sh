#!/bin/bash
# TXN-AA-003 close: Release kds_server for A (opening 88c62d407) and B (closing 0dc3059d0), from git archive copies.
set -eu
W=~/bench-runs/txn-aa-003; R=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-txn-aa-003
for x in "A 88c62d407" "B 0dc3059d0"; do
  set -- $x; arm=$1; c=$2
  rm -rf $W/src-$arm; mkdir -p $W/src-$arm
  git -C $R archive $c | tar -x -C $W/src-$arm
  cmake -S $W/src-$arm -B $W/build-$arm -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_SIM=OFF > $W/build-$arm.log 2>&1
  cmake --build $W/build-$arm --target kds_server -j8 >> $W/build-$arm.log 2>&1
  cp $W/build-$arm/kds_server $W/bin/kds_server-$arm
  echo "$arm $c $(sha256sum $W/bin/kds_server-$arm)"
done
