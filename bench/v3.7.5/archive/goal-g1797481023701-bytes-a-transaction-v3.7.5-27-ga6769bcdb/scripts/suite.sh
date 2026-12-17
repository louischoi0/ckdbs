cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r9
ctest --test-dir build -LE bs-nightly -j 16 --output-on-failure > $HOME/bench-runs/g1797481023701/suite.log 2>&1; rc=$?; tail -15 $HOME/bench-runs/g1797481023701/suite.log; exit $rc
