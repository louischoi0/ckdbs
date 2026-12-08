#!/bin/bash
# WAL-AG-001-S2: the close's cells, base (kds_server.base, 61a0993ec) against
# build (kds_server.build), in one window. Usage: s2_run.sh <outdir>
#   1. idle: four servers at once - base/build x cores 1/8 - 330 s, under
#      strace; counts only.
#   2. trickle: base and build at once, cores 8, one INSERT a second for
#      300 s, under strace; counts and each statement's latency.
#   3. loaded: cores 8, servers pinned to CPUs 0-7, four connections of
#      1,024-row INSERTs, 60 s a rep; arms alternated ABAB...; rows/s and
#      the runs taken.
set -u
OUT=$1
H=$HOME/bench-runs/wal-ag-001
BASE=$H/kds_server.base
BUILD=$H/kds_server.build3
mkdir -p "$OUT"
echo "phase reversed $(date -u +%T)" >> "$OUT/progress"
for rep in 1 2 3; do
  for arm in build base; do
    BIN=$BASE; [ $arm = build ] && BIN=$BUILD
    D="$OUT/rev-$arm-r$rep"
    "$H/s2_server.sh" "$BIN" "$D" 8 26021 26121 0 0-7 >/dev/null
    python3 -I "$H/s2_client.py" setup 26121 >/dev/null
    python3 -I "$H/s2_client.py" load 26121 60 4 "$D/load.txt" >/dev/null
    python3 -I "$H/s2_client.py" meta 26121 > "$D/meta.txt"
    [ $rep = 3 ] && python3 -I "$H/s2_client.py" sql 26121 "SELECT * FROM sys.wait_stats" > "$D/wait_stats.txt"
    kill -TERM "$(cat "$D/server.pid")"
    while kill -0 "$(cat "$D/server.pid")" 2>/dev/null; do sleep 1; done
    rm -rf "$D/kds.db" "$D/kds.db.wal"
    echo "rev $arm r$rep $(cat "$D/load.txt") $(date -u +%T)" >> "$OUT/progress"
  done
done
echo "done $(date -u +%T)" >> "$OUT/progress"
