#!/bin/bash
# build.sh <source-tree> <build-dir> <bin-dir>
#
# GC's measured binaries: `kds_server`, Release, **with frame pointers**
# (-fno-omit-frame-pointer -mno-omit-leaf-frame-pointer), so `perf record
# --call-graph fp` names who calls `sched_yield` (the order's H6) without a
# second build; and eqbench, release. Every GC cell and both arms of every GC
# A/B run binaries built by this script, so the frame pointers' cost is in
# both arms and in no difference. A figure from these binaries is not set
# beside one from a build without frame pointers.
# The build tree and the copies are on disk (bench/README.md rules 1 to 3).
set -eu
src=$1 build=$2 bin=$3
cmake -S "$src" -B "$build" -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF \
  -DCMAKE_CXX_FLAGS="-fno-omit-frame-pointer -mno-omit-leaf-frame-pointer" > "$build.configure.log" 2>&1
cmake --build "$build" -j 8 --target kds_server > "$build.build.log" 2>&1
mkdir -p "$bin"
cp "$build/kds_server" "$bin/kds_server"
if [ ! -x "$bin/eqbench" ]; then
  # The harness's target directory beside the server's build tree, on disk
  # and out of the source tree.
  (cd "$src/tools/eqbench" && CARGO_TARGET_DIR="$build-eqbench" cargo build --release \
    > "$build.eqbench.log" 2>&1)
  cp "$build-eqbench/release/eqbench" "$bin/eqbench"
fi
git -C "$src" describe --tags > "$bin/describe.txt"
sha256sum "$bin/kds_server" "$bin/eqbench" > "$bin/sha256.txt"
cat "$bin/describe.txt" "$bin/sha256.txt"
