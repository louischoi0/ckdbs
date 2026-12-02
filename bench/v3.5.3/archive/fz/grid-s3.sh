#!/bin/bash
# grid-s3.sh <run-root> <bin-dir>: FZ-S3's cells - the harness on the server's CPUs (H6) and PostgreSQL's backends on the same shapes (FZ-Q5) - one run each, in order;
# progress in <run-root>/progress (one line a cell started and ended).
set -u
root=$1 bin=$2; HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$root"; P=$root/progress
cells=(
  "c4-t32-shared kds 4 32 8 group shared" "c4-t8-shared kds 4 8 8 group shared"
  "pg-c4-t32 pg 4 32 8 group apart" "pg-c4-t8 pg 4 8 8 group apart")
echo "grid start $(date -u +%FT%TZ)" >> "$P"
for c in "${cells[@]}"; do
  set -- $c
  echo "start $1 $(date -u +%T)" >> "$P"
  "$HERE/cell.sh" "$root" "$1" "$bin" "$2" "$3" "$4" "$5" "$6" 30 "$7"
  echo "end $1 $(date -u +%T) $(cat "$root/$1/rc" 2>/dev/null) $(cat "$root/$1/FAIL" 2>/dev/null)" >> "$P"
done
echo "grid done $(date -u +%FT%TZ)" >> "$P"
