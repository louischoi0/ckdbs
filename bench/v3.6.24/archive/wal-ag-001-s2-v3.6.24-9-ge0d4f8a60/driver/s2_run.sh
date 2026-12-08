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
BUILD=$H/kds_server.build
mkdir -p "$OUT"
echo "phase idle $(date -u +%T)" >> "$OUT/progress"
i=0
for arm in base build; do
  for c in 1 8; do
    i=$((i + 1))
    BIN=$BASE; [ $arm = build ] && BIN=$BUILD
    "$H/s2_server.sh" "$BIN" "$OUT/idle-$arm-c$c" "$c" $((26000 + i)) $((26100 + i)) 1 >/dev/null
  done
done
sleep 330
for d in "$OUT"/idle-*; do kill -TERM "$(cat "$d/server.pid")"; done
sleep 5
echo "phase trickle $(date -u +%T)" >> "$OUT/progress"
"$H/s2_server.sh" "$BASE" "$OUT/trickle-base" 8 26011 26111 1 >/dev/null
"$H/s2_server.sh" "$BUILD" "$OUT/trickle-build" 8 26012 26112 1 >/dev/null
python3 -I "$H/s2_client.py" setup 26111 >/dev/null
python3 -I "$H/s2_client.py" setup 26112 >/dev/null
python3 -I "$H/s2_client.py" trickle 26111 300 "$OUT/trickle-base/latency.csv" &
P1=$!
python3 -I "$H/s2_client.py" trickle 26112 300 "$OUT/trickle-build/latency.csv" &
P2=$!
wait $P1 $P2
python3 -I "$H/s2_client.py" meta 26111 > "$OUT/trickle-base/meta.txt"
python3 -I "$H/s2_client.py" meta 26112 > "$OUT/trickle-build/meta.txt"
kill -TERM "$(cat "$OUT/trickle-base/server.pid")" "$(cat "$OUT/trickle-build/server.pid")"
sleep 5
echo "phase loaded $(date -u +%T)" >> "$OUT/progress"
for rep in 1 2 3; do
  for arm in base build; do
    BIN=$BASE; [ $arm = build ] && BIN=$BUILD
    D="$OUT/load-$arm-r$rep"
    "$H/s2_server.sh" "$BIN" "$D" 8 26021 26121 0 0-7 >/dev/null
    python3 -I "$H/s2_client.py" setup 26121 >/dev/null
    python3 -I "$H/s2_client.py" load 26121 60 4 "$D/load.txt" >/dev/null
    python3 -I "$H/s2_client.py" meta 26121 > "$D/meta.txt"
    [ $rep = 3 ] && python3 -I "$H/s2_client.py" sql 26121 "SELECT * FROM sys.wait_stats" > "$D/wait_stats.txt"
    kill -TERM "$(cat "$D/server.pid")"
    while kill -0 "$(cat "$D/server.pid")" 2>/dev/null; do sleep 1; done
    rm -rf "$D/kds.db" "$D/kds.db.wal"
    echo "load $arm r$rep $(cat "$D/load.txt") $(date -u +%T)" >> "$OUT/progress"
  done
done
echo "done $(date -u +%T)" >> "$OUT/progress"
