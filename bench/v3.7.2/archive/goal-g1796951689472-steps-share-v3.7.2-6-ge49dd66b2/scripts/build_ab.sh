#!/bin/bash
# Builds the two arms in the r5 worktree's build-release: B at the branch head, A at the commit before it
# (the half, with the publish_pages report field). Leaves the worktree on its branch.
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r5
R=$HOME/bench-runs/g1796951689472
BR=goal/1796863935153/r5
cd $W || exit 2
if [ -n "$(git status --porcelain -- src include tests CMakeLists.txt)" ]; then echo "dirty tree"; exit 2; fi
headc=$(git rev-parse --short HEAD)
$R/build.sh B kds_server || exit 1
sha256sum $R/kds_server-B
git checkout -q --detach HEAD~1 || exit 1
echo "A at $(git rev-parse --short HEAD)"
$R/build.sh A kds_server; rc=$?
sha256sum $R/kds_server-A
git checkout -q $BR
echo "back on $(git rev-parse --abbrev-ref HEAD) $(git rev-parse --short HEAD) (was $headc)"
# leave the build tree at the head's sources
$R/build.sh - kds_server
exit $rc
