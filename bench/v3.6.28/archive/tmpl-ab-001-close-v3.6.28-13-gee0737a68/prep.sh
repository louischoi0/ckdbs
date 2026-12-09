#!/bin/sh
# S6: under the build lock - the two release servers of the close's A/B (copies of the tree, on disk),
# then the Debug test binary and the reclaim cell with its diagnostic.
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-tmpl-ab-001
R=$HOME/bench-runs/tmpl-ab-001-close
D=/tmp/claude-1000/tmpl-s6
T=$D/times.log
echo "prep asked $(date -u +%s)" >> $T
cat > $D/prep-inner.sh <<'INNER'
#!/bin/sh
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-tmpl-ab-001
R=$HOME/bench-runs/tmpl-ab-001-close
D=/tmp/claude-1000/tmpl-s6
T=$D/times.log
echo "prep got $(date -u +%s)" >> $T
one() {
  arm=$1; sha=$2
  rm -rf $R/src-$arm; mkdir -p $R/src-$arm
  git -C $W archive $sha | tar -x -C $R/src-$arm
  cd $R/src-$arm
  cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_SIM=OFF -DKDS_WAL_SEGMENT_POOL=ON > $R/build-$arm.log 2>&1
  cmake --build build-release --target kds_server -j10 >> $R/build-$arm.log 2>&1
  echo "build-$arm exit $?" >> $T
  cp build-release/src/kds_server $R/bin/kds_server_$arm 2>/dev/null || cp $(find build-release -name kds_server -type f | head -1) $R/bin/kds_server_$arm
}
one A 55f069866 &
one B d5a9b271c &
wait
echo "release built $(date -u +%s)" >> $T
sha256sum $R/bin/kds_server_A $R/bin/kds_server_B > $R/bin/sha256.txt
cmake --build $W/build -j20 --target kds_tests > $D/build-diag.log 2>&1
echo "diag build exit $?" >> $T
echo "diag built $(date -u +%s)" >> $T
$W/build/tests/kds_tests --gtest_filter='DropTableReclaimTest.*' --gtest_brief=1 > $D/test-diag.log 2>&1
echo "diag test exit $?" >> $T
echo "diag ran $(date -u +%s)" >> $T
INNER
chmod +x $D/prep-inner.sh
/home/ukjin/workspaces/orchestration/bin/mlock build -- $D/prep-inner.sh
echo "prep done $(date -u +%s)" >> $T
