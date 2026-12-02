#!/bin/bash
# s1_build.sh <expected-branch> <bin-dir>
# GF-S1's measured binaries: kds_server by GC's recipe (bench/v3.5.3/archive/gc/build.sh:
# Release, frame pointers, no tests, no sim) in GF's own build tree on disk, -j16 where GC's
# script says -j8 (the compiler's parallelism changes no object). eqbench is GE's copy
# (bin-s6, built at a20f3c1cc; tools/eqbench does not differ from it at this tree).
# Refuses a tree whose build inputs are uncommitted, and a branch other than the one named.
set -u
ROOT=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gf
BUILD=/home/ukjin/bench-runs/gf/build-release
want=$1 bin=$2
L=/home/ukjin/bench-runs/gf/s1/times.log
[ "$(git -C "$ROOT" branch --show-current)" = "$want" ] || { echo "not on $want"; exit 1; }
[ -z "$(git -C "$ROOT" status --porcelain -- include src tests tools contrib sim CMakeLists.txt cmake)" ] || { echo "a build input is uncommitted"; exit 1; }
git -C "$ROOT" diff --quiet a20f3c1cc HEAD -- tools/eqbench || { echo "eqbench differs from a20f3c1cc"; exit 1; }
t0=$(date +%s)
cmake -S "$ROOT" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_TESTS=OFF -DKDS_BUILD_SIM=OFF \
  -DCMAKE_CXX_FLAGS="-fno-omit-frame-pointer -mno-omit-leaf-frame-pointer" > "$BUILD.configure.log" 2>&1 || { echo "configure failed"; tail -5 "$BUILD.configure.log"; exit 1; }
cmake --build "$BUILD" -j 16 --target kds_server > "$BUILD.build.log" 2>&1
rc=$?
secs=$(( $(date +%s) - t0 ))
echo "$(date -u +%T) build $want -> $bin rc=$rc ${secs}s objects=$(grep -c 'Building CXX' "$BUILD.build.log")" | tee -a "$L"
[ "$rc" = 0 ] || { grep -n "error" "$BUILD.build.log" | head -20; exit 1; }
mkdir -p "$bin"
cp "$BUILD/kds_server" "$bin/kds_server"
cp /home/ukjin/bench-runs/ge/bin-s6/eqbench "$bin/eqbench"
git -C "$ROOT" describe --tags > "$bin/describe.txt"
git -C "$ROOT" rev-parse HEAD >> "$bin/describe.txt"
sha256sum "$bin/kds_server" "$bin/eqbench" > "$bin/sha256.txt"
cat "$bin/describe.txt" "$bin/sha256.txt"
