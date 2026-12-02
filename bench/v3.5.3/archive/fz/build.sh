#!/bin/bash
# build.sh <source-tree> <build-dir> <bin-dir>
#
# FZ's measured binaries (instructions/v3.2.0/workorder-fz-run-queue-wait.md):
# `kds_server` Release, no extra flags, and eqbench release. The build tree
# and the copies are on disk (bench/README.md rules 1 to 3).
set -eu
src=$1 build=$2 bin=$3
cmake -S "$src" -B "$build" -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF \
  > "$build.configure.log" 2>&1
cmake --build "$build" -j 12 --target kds_server > "$build.build.log" 2>&1
mkdir -p "$bin"
cp "$build/kds_server" "$bin/kds_server"
if [ ! -x "$bin/eqbench" ]; then
  (cd "$src/tools/eqbench" && CARGO_TARGET_DIR="$build-eqbench" cargo build --release \
    > "$build.eqbench.log" 2>&1)
  cp "$build-eqbench/release/eqbench" "$bin/eqbench"
fi
git -C "$src" describe --tags > "$bin/describe.txt"
sha256sum "$bin/kds_server" "$bin/eqbench" > "$bin/sha256.txt"
cat "$bin/describe.txt" "$bin/sha256.txt"
