#!/bin/sh
export PREFIX=/data/data/com.termux/files/usr PATH=$PATH:/data/data/com.termux/files/usr/bin
S=/home/ukjin/bench-runs/gd/s4
OFF=/home/ukjin/bench-runs/gd/s3/off-build
M=/home/ukjin/workspaces/orchestration/bin/mlock
cd /home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gd
date +%s > $S/bench-build.queued
$M build -- sh -c "date +%s > $S/bench-build.start; (cmake -S . -B build-release -DKDS_BUILD_BENCH=ON && cmake --build build-release --target kds_coro_frame_price_bench -j4 && cmake -S . -B $OFF -DKDS_BUILD_BENCH=ON && cmake --build $OFF --target kds_coro_frame_price_bench -j4) > $S/bench-build.log 2>&1; echo \$? > $S/bench-build.rc; date +%s > $S/bench-build.end"
[ "$(cat $S/bench-build.rc)" = 0 ] || { touch $S/chain.done; exit 1; }
cp build-release/kds_coro_frame_price_bench $S/price.on; cp $OFF/kds_coro_frame_price_bench $S/price.off
date +%s > $S/price.queued
$M measure -- sh -c "date +%s > $S/price.start; for r in 1 2 3; do for x in on off; do echo \"== run \$r \$x\"; $S/price.\$x --cpu 3; echo \"rc \$?\"; done; done > $S/price.log 2>&1; date +%s > $S/price.end"
date +%s > $S/h4.queued
$M measure -- sh -c "date +%s > $S/h4.start; python3 tools/gd_s3_h4.py --bin $S/kds_server.B.85d92ba8e --workdir $S/h4work --out $S/h4.json --cores 4 --k 1000 --windows 6 --shapes point,update1,named_point,join_point,range201,update1_group > $S/h4.log 2>&1; echo \$? > $S/h4.rc; date +%s > $S/h4.end"
touch $S/chain.done
