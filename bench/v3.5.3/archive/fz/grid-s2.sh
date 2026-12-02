#!/bin/bash
# grid-s2.sh <run-root> <bin-dir>: FZ-S2's cells, one run each, in order;
# progress in <run-root>/progress (one line a cell started and ended).
set -u
root=$1 bin=$2; HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$root"; P=$root/progress
cells=(
  "c1-t8 1 8 8 group" "c1-t32 1 32 8 group"
  "c4-t8 4 8 8 group" "c4-t16 4 16 8 group" "c4-t32 4 32 8 group" "c4-t64 4 64 8 group"
  "c4-t32-relaxed 4 32 8 relaxed" "c4-t32-w32 4 32 32 group"
  "c8-t8 8 8 8 group" "c8-t32 8 32 8 group")
echo "grid start $(date -u +%FT%TZ)" >> "$P"
for c in "${cells[@]}"; do
  set -- $c
  echo "start $1 $(date -u +%T)" >> "$P"
  "$HERE/cell.sh" "$root" "$1" "$bin" kds "$2" "$3" "$4" "$5" 30
  echo "end $1 $(date -u +%T) $(cat "$root/$1/rc" 2>/dev/null) $(cat "$root/$1/FAIL" 2>/dev/null)" >> "$P"
done
echo "grid done $(date -u +%FT%TZ)" >> "$P"
