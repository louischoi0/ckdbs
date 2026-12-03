#!/bin/bash
# build.sh: WAL-AB-002-S3's two arms from one commit (order section 3): A, the pool off; B', the
# pool on (KDS_WAL_SEGMENT_POOL=ON). GF's recipe (Release, frame pointers, no tests, no sim),
# two build trees on disk built side by side at -j10 each. eqbench is WAL-AB-001-S4 bin-a copy (sha256 cda601dd...; GE bin-s6 no longer on disk).
set -u
ROOT=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-wal-ab-002
S3=/home/ukjin/bench-runs/wal-ab-002/s3
[ -z "$(git -C "$ROOT" status --porcelain -- include src tests tools contrib sim CMakeLists.txt cmake)" ] || { echo "a build input is uncommitted"; exit 1; }
# eqbench's source at HEAD differs from a20f3c1cc by one doc-comment line (a path) in engine.rs and
# its README; no code. Checked as: the diff is exactly one removed and one added line.
[ "$(git -C "$ROOT" diff a20f3c1cc HEAD -- tools/eqbench/src | grep -cE '^[-+][^-+]')" = 2 ] || { echo "eqbench code differs from a20f3c1cc"; exit 1; }
one() {  # arm pool
  B=$S3/build-$1
  cmake -S "$ROOT" -B "$B" -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF \
    -DKDS_WAL_SEGMENT_POOL=$2 -DCMAKE_CXX_FLAGS="-fno-omit-frame-pointer -mno-omit-leaf-frame-pointer" > "$B.configure.log" 2>&1 || { echo "$1 configure failed"; return 1; }
  cmake --build "$B" -j 10 --target kds_server > "$B.build.log" 2>&1 || { echo "$1 build failed"; grep -n error "$B.build.log" | head; return 1; }
  d=$S3/bin-$1; mkdir -p "$d"
  cp "$B/kds_server" "$d/kds_server"; cp /home/ukjin/bench-runs/wal-ab-001/s4/bin-a/eqbench "$d/eqbench"
  { git -C "$ROOT" describe --tags; git -C "$ROOT" rev-parse HEAD; echo "KDS_WAL_SEGMENT_POOL=$2"; } > "$d/describe.txt"
  sha256sum "$d/kds_server" "$d/eqbench" > "$d/sha256.txt"
}
t0=$(date +%s)
one a OFF & pa=$!
one bp ON & pb=$!
wait $pa; ra=$?; wait $pb; rb=$?
echo "$(date -u +%T) build a rc=$ra bp rc=$rb $(( $(date +%s) - t0 ))s"
cat $S3/bin-a/describe.txt $S3/bin-bp/describe.txt $S3/bin-a/sha256.txt $S3/bin-bp/sha256.txt 2>/dev/null
[ $ra = 0 ] && [ $rb = 0 ]
