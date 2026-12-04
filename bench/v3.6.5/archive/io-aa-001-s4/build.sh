#!/bin/bash
# Release builds of the opening commit (O) and S3's commit (S) from clean archives.
set -e
R=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-aa-001
B=$HOME/bench-runs/io-aa-001/s4
for pair in O:4377c407e S:765451c59; do
  arm=${pair%%:*}; c=${pair#*:}
  rm -rf $B/src-$arm; mkdir -p $B/src-$arm $B/build-$arm
  git -C $R archive $c | tar -x -C $B/src-$arm
  cmake -S $B/src-$arm -B $B/build-$arm -DCMAKE_BUILD_TYPE=Release >/dev/null
  cmake --build $B/build-$arm --target kds_server -j12 >/dev/null
  cp $B/build-$arm/kds_server $B/kds_server_$arm
  echo "$arm $c $(sha256sum $B/kds_server_$arm | cut -c1-16)"
done
