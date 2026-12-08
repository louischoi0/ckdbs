#!/bin/bash
set -e
R=$HOME/bench-runs/tmpl-aa-001-close
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/tmpl-aa-001-delivery-as-one-call
arm=$1; sha=$2
mkdir -p $R/src-$arm
git -C $W archive $sha | tar -x -C $R/src-$arm
cd $R/src-$arm
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_SIM=OFF -DKDS_WAL_SEGMENT_POOL=ON > $R/build-$arm.log 2>&1
cmake --build build-release --target kds_server -j10 >> $R/build-$arm.log 2>&1
echo done > $R/build-$arm.done
