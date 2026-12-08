#!/bin/bash
# WAL-AG-001-S2b: the idle cell again after the data floor's fix, 600 s,
# base and build at cores 1 and 8 at once, under strace. Usage: s2b_idle.sh <out>
set -u
OUT=$1; H=$HOME/bench-runs/wal-ag-001
mkdir -p "$OUT"
echo "start $(date -u +%T)" >> "$OUT/progress"
i=0
for arm in base build2; do
  for c in 1 8; do
    i=$((i + 1))
    "$H/s2_server.sh" "$H/kds_server.$arm" "$OUT/idle-$arm-c$c" "$c" $((26200 + i)) $((26300 + i)) 1 >/dev/null
  done
done
for m in 1 2 3 4 5 6 7 8 9 10; do sleep 60; echo "t=${m}m $(date -u +%T)" >> "$OUT/progress"; done
for d in "$OUT"/idle-*; do kill -TERM "$(cat "$d/server.pid")"; done
sleep 5
echo "done $(date -u +%T)" >> "$OUT/progress"
