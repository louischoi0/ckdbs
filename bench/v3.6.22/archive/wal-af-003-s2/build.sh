#!/bin/sh
set -e
ROOT=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-wal-af-003
B=$ROOT/build-release
date -u '+start %F %T UTC'
cmake -S "$ROOT" -B "$B" -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_SIM=OFF -DKDS_WAL_SEGMENT_POOL=ON >/dev/null
cmake --build "$B" -j16 --target kds_server
mkdir -p /home/ukjin/bench-runs/dpa/bin
cp "$B/kds_server" /home/ukjin/bench-runs/dpa/bin/kds_server-wal-af-003-s1-288e3b364
cd /home/ukjin/bench-runs/dpa/bin && sha256sum kds_server-wal-af-003-s1-288e3b364 > kds_server-wal-af-003-s1-288e3b364.sha256
date -u '+built %F %T UTC'
