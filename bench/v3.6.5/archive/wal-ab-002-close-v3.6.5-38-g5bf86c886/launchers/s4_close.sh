#!/bin/bash
# s4_close.sh <run-dir>: WAL-AB-002-S4's close overhead A/B (CLAUDE.md step 3), opening commit
# 4dae55e9e (the work branch's cut; S0 and S1 changed no build input) against closing build inputs
# 7c5b194c4 (S3's bin-a, pool off = the default; S3 and S4 change docs and bench only).
# Method DEV-TMPFS (log on /dev/shm, removed per cell; data file on disk): server CPU an operation
# with no device; GE's cell.sh unmodified, scenario 5, 32 terminals, 8 warehouses, group, 30 s,
# 4 cores, order O C O C. Release, GF's flags, both arms.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-wal-ab-002
S4=/home/ukjin/bench-runs/wal-ab-002/s4; RUN=$1
GE=$REPO/bench/v3.6.2/archive/ge
mkdir -p "$RUN"; say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
say start
if [ ! -x $S4/bin-o/kds_server ]; then
  rm -rf $S4/src-o; mkdir -p $S4/src-o
  git -C $REPO archive 4dae55e9e | tar -x -C $S4/src-o
  cmake -S $S4/src-o -B $S4/build-o -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF \
    -DCMAKE_CXX_FLAGS="-fno-omit-frame-pointer -mno-omit-leaf-frame-pointer" > $S4/build-o.configure.log 2>&1 || { say "configure failed"; exit 1; }
  cmake --build $S4/build-o -j 12 --target kds_server > $S4/build-o.log 2>&1 || { say "build failed"; exit 1; }
  mkdir -p $S4/bin-o; cp $S4/build-o/kds_server $S4/bin-o/; cp $S4/../s3/bin-a/eqbench $S4/bin-o/
  { echo 4dae55e9e; git -C $REPO describe --tags 4dae55e9e; echo KDS_WAL_SEGMENT_POOL=OFF; } > $S4/bin-o/describe.txt
  sha256sum $S4/bin-o/* > $S4/bin-o/sha256.txt.new; mv $S4/bin-o/sha256.txt.new $S4/bin-o/sha256.txt
  say "built opening"
fi
C=$S4/../s3/bin-a
for x in ${CELLS:-o1:$S4/bin-o c1:$C o2:$S4/bin-o c2:$C}; do
  tag=${x%%:*} bin=${x#*:}
  say "cell $tag"
  "$GE/cell.sh" "$RUN" "$tag" "$bin" 4 32 8 group 30 "" "/dev/shm/kds-s4-$tag" > "$RUN/$tag.log" 2>&1
  say "cell $tag rc=$(cat $RUN/$tag/rc 2>/dev/null) $(cat $RUN/$tag/FAIL 2>/dev/null)"
done
say end; touch "$RUN/finished"
