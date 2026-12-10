#!/bin/bash
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r3
R=$HOME/bench-runs/g1796882317000
bash $R/build.sh kds_server | tail -2 && cp $W/build-release/kds_server $R/kds_server-B && sha256sum $R/kds_server-B
bash $R/build_debug.sh
bash $R/suite.sh
