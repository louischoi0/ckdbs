cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r8; R=$HOME/bench-runs/g1797383496312
$R/build.sh G || exit 1
scripts/build.sh > $R/build-dbg.log 2>&1 || { tail -30 $R/build-dbg.log; exit 1; }
ctest --test-dir build -R 'WalWriter|ConfigFile' --output-on-failure | tail -15
