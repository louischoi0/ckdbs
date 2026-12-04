#!/bin/sh
# WAL-AB-001-S4: the two arms' binaries, copied and hashed (bench/README.md rule 3).
#   bin-a  the order's opening commit, 1c4edbfe8, as S2's H3 built it (Release)
#   bin-b  c93ee5bab built Release with -DKDS_WAL_SEGMENT_POOL=ON (build-pool/)
# eqbench is GF's copy, the same file in both.
set -eu
R=/home/ukjin/bench-runs/wal-ab-001
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip
mkdir -p "$R/s4/bin-a" "$R/s4/bin-b"
cp "$R/h3/kds_server.A.1c4edbfe8" "$R/s4/bin-a/kds_server"
cp "$W/build-pool/kds_server" "$R/s4/bin-b/kds_server"
cp /home/ukjin/bench-runs/gf/bin-a/eqbench "$R/s4/bin-a/eqbench"
cp /home/ukjin/bench-runs/gf/bin-a/eqbench "$R/s4/bin-b/eqbench"
sha256sum "$R/s4/bin-a/kds_server" "$R/s4/bin-a/eqbench" "$R/s4/bin-b/kds_server" "$R/s4/bin-b/eqbench" > "$R/s4/binaries-sha256.txt"
cat "$R/s4/binaries-sha256.txt"
ls -la "$W/build-pool/kds_server" "$R/h3/kds_server.A.1c4edbfe8"
grep -E '^(CMAKE_BUILD_TYPE|KDS_WAL_SEGMENT_POOL|CMAKE_CXX_FLAGS_RELEASE|CMAKE_CXX_FLAGS):' "$W/build-pool/CMakeCache.txt" "$R/srcA/build-release/CMakeCache.txt"
df -T "$R/s4" | tail -1
ls /home/ukjin/bench-runs/gf/bin/
