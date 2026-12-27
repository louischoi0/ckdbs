set -e
W=~/bench-runs/type-ab-001/s4; R=~/workspaces/ckdbs/.claude/worktrees/wf-type-ab-001
cd $R
date -u '+%F %T UTC build began'
for t in ${1:-a b}; do cmake -S $W/$t-src -B $W/$t-build -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_BENCH=OFF -DKDS_BUILD_TESTS=OFF >/dev/null
cmake --build $W/$t-build -j20 --target kds_server 2>&1 | tail -1; cp $W/$t-build/kds_server $W/bin/kds_server_$t
bash bench/v3.7.5/archive/plan-ab-001-s4/layouts.sh $W/$t-build $W/bin/${t^^} 8; done
sha256sum $W/bin/kds_server_* ; date -u '+%F %T UTC build ended'
