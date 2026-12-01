#!/bin/bash
# run.sh <stage> <run-root> <deadline-epoch>
#
# The cells of one FN stage, in order, each through cell.sh. A cell whose
# `done` exists is skipped, so a relaunch resumes; a cell that would start
# past the deadline is not run and is named in <run-root>/cut.txt (FN-R6).
#   s1    the harness check: 8 warehouses and 32 warehouses, 4 cores, KDS,
#         a 10 s mix - the five checks and the 32-warehouse load time
#   s2    FN-S2, cores = 4      s3    FN-S3, cores = 8
#         Round 1: 4 cells x 2 engines, KDS first. Round 2, the engine order
#         rotated: the two 32-terminal cells only, and its PostgreSQL in
#         profile mode (the wait sample) - so PostgreSQL's two rounds differ
#         by the instruments, and a results file says so. **Cut to fit the
#         20-minute stage budget** (FN-R6), sized by FN-S1's load times (a
#         32-warehouse cell is about 2.5 minutes, 80 to 110 s of it the
#         load): the mix is 30 s, not the baseline's 40, and the 8-terminal
#         cells have no second round. The order's own cut - the 8-warehouse
#         cells' second round - does not fit: two rounds of the 32-warehouse
#         cells alone are 10 minutes beside round 1's 14.
#   s4    FN-S4: rA16's cell (16 cores, 8 terminals, relaxed) and the same
#         server idle, each under strace -c -f
set -u
stage=$1 root=$2 deadline=$3
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$root"; [ -e "$root/stage.done" ] && exit 0
cell() {  # tag engine cores terminals warehouses durability seconds [mode]
  [ -e "$root/$1/done" ] && return
  if [ "$(date +%s)" -ge "$deadline" ]; then grep -qx "$1" "$root/cut.txt" 2>/dev/null || echo "$1" >> "$root/cut.txt"; return; fi
  echo "$1 start $(date -u +%T)" >> "$root/status"; date -u +%FT%TZ > "$root/heartbeat"
  "$HERE/cell.sh" "$root" "$@"
  echo "$1 end $(cat "$root/$1/rc" 2>/dev/null) $(date -u +%T)" >> "$root/status"; date -u +%FT%TZ > "$root/heartbeat"
}
floor() {  # cores
  local n=$1 w t
  for w in 8 32; do for t in 8 32; do
    cell "r1-w$w-t$t-kds" kds "$n" $t $w group 30
    cell "r1-w$w-t$t-pg" pg "$n" $t $w - 30
  done; done
  for w in 32 8; do
    cell "r2-w$w-t32-pg" pg "$n" 32 $w - 30 profile
    cell "r2-w$w-t32-kds" kds "$n" 32 $w group 30
  done
}
case "$stage" in
s1) cell "check-w8" kds 4 8 8 group 10; cell "check-w32" kds 4 8 32 group 10
    cell "check-w32-relaxed" kds 4 8 32 relaxed 10; cell "check-w32-pg" pg 4 8 32 - 10 ;;
s2) floor 4 ;;
s3) floor 8 ;;
s4) cell "rA16-strace" kds 16 8 8 relaxed 40 strace; cell "idle16-strace" kds 16 8 8 relaxed 40 idle ;;
*) echo "unknown stage $stage" >&2; exit 2 ;;
esac
echo "ended $(date -u +%FT%TZ)" > "$root/stage.done"
