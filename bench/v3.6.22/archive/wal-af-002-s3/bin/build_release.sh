#!/bin/bash
# build_release.sh <src-root> <bin-dir> <build-dir>: kds_server by WAL-AF-001's recipe (Release,
# frame pointers, no tests, no sim) in a build tree on disk; eqbench is WAL-AD-001's copy.
set -u
ROOT=$1 bin=$2 BUILD=$3
W=/home/ukjin/bench-runs/wal-af-002
t0=$(date +%s)
cmake -S "$ROOT" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF \
  -DCMAKE_CXX_FLAGS="-fno-omit-frame-pointer -mno-omit-leaf-frame-pointer" > "$BUILD.configure.log" 2>&1 || { echo "configure failed"; tail -5 "$BUILD.configure.log"; exit 1; }
cmake --build "$BUILD" -j 12 --target kds_server > "$BUILD.build.log" 2>&1
rc=$?
echo "$(date -u +%T) build $ROOT -> $bin rc=$rc $(( $(date +%s) - t0 ))s" | tee -a "$W/times.log"
[ "$rc" = 0 ] || { grep -n "error" "$BUILD.build.log" | head -20; exit 1; }
mkdir -p "$bin"; cp "$BUILD/kds_server" "$bin/kds_server"; cp /home/ukjin/bench-runs/wal-ad-001/bin/eqbench "$bin/eqbench"
sha256sum "$bin/kds_server" "$bin/eqbench" > "$bin/sha256.txt"; cat "$bin/sha256.txt"
