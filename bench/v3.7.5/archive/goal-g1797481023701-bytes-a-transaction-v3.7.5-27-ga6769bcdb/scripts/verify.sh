cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/goal-1796863935153-r9
cmake --build build-release --target kds_server -j 16 > /home/ukjin/bench-runs/g1797481023701/build-verify.log 2>&1 || exit 9
for f in /home/ukjin/bench-runs/g1797481023701/kds_server-B build-release/kds_server; do objcopy -O binary --only-section=.text $f /dev/stdout | sha256sum; sha256sum $f; done
python3 scripts/bs/io_sweep.py build/ckdbs-sim --kinds power-loss-at-page-write --jobs 12
