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
#   s4a   FN-S4a: rA16's cell again and the same server idle, each sampled
#         by perf (the kernel time by symbol, which FN-S4's strace counts
#         could not divide)
#   s1a   FN-S1's close-driver arm: tools/db_close.py with one binary as A
#         and as B, at cores 1 and 4 - `shared` (driver and server under
#         `taskset -c 0-7`, the closes' placement) against `split` (server on
#         P-cores 0-7, driver on E-cores 8-23), three rounds each way taken
#         one round an invocation and interleaved, the last round with
#         --ash-last; then FN-Q7's control, the driver's 4 clients on 4
#         E-cores and on 1. **Cut to fit** (FN-R6): three of the driver's
#         seven cells (a read, an update, an insert), a 6 s window after 2 s,
#         no pressure cell and no recovery; the control one round, two cells.
#   s3a   FN-S3a, the round trip: cores = 4, 32 terminals, warehouses 8 and
#         32, added round trips 0, 200 and 600 us, KDS group against
#         PostgreSQL, one round, the engine order rotated a setting; every
#         cell inside ns.sh's private namespace and collecting its waits
#         (FN_ASH=1). **Cut to fit**: the two 32-warehouse cells at 600 us
#         are not run (the order's own first cut).
set -u
stage=$1 root=$2 deadline=$3
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../../.." && pwd)
BIN=${FN_BIN:-$HOME/bench-runs/fn/bin}
mkdir -p "$root"; [ -e "$root/stage.done" ] && exit 0
cell() {  # tag engine cores terminals warehouses durability seconds [mode]
  [ -e "$root/$1/done" ] && return
  if [ "$(date +%s)" -ge "$deadline" ]; then grep -qx "$1" "$root/cut.txt" 2>/dev/null || echo "$1" >> "$root/cut.txt"; return; fi
  echo "$1 start $(date -u +%T)" >> "$root/status"; date -u +%FT%TZ > "$root/heartbeat"
  ${FN_NS:+"$HERE/ns.sh"} "$HERE/cell.sh" "$root" "$@"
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
close_arm() {  # tag driver-command... : one round of the close driver, A and B the same binary
  local tag=$1; shift
  [ -e "$root/$tag.done" ] && return
  if [ "$(date +%s)" -ge "$deadline" ]; then grep -qx "$tag" "$root/cut.txt" 2>/dev/null || echo "$tag" >> "$root/cut.txt"; return; fi
  echo "$tag start $(date -u +%T)" >> "$root/status"; date -u +%FT%TZ > "$root/heartbeat"
  rm -rf "$root/$tag.jsonl" "$root/$tag.work"
  "$@" --binA "$BIN/kds_server" --binB "$BIN/kds_server" --workdir "$root/$tag.work" --port 15811 --out "$root/$tag.jsonl" \
    --rounds 1 --secs 6 --warm 2 --clients 4 --pressure "" --no-recovery --cores 1,4 > "$root/$tag.err" 2>&1 && touch "$root/$tag.done"
  cp "$root/$tag.work/progress.log" "$root/$tag.progress" 2>/dev/null; rm -rf "$root/$tag.work"
  echo "$tag end $(date -u +%T)" >> "$root/status"; date -u +%FT%TZ > "$root/heartbeat"
}
close_aa() {
  local r last drv="python3 $REPO/tools/db_close.py" cells="select-pk:10000,update-lit:1000,insert:0"
  shared() { close_arm "shared-r$r" taskset -c 0-7 $drv --cells $cells $last; }
  split() { close_arm "split-r$r" $drv --server-cpus 0-7 --client-cpus 8-23 --cells $cells $last; }
  for r in 1 2 3; do
    last=""; [ $r = 3 ] && last=--ash-last
    if [ $r = 2 ]; then split; shared; else shared; split; fi
  done
  close_arm "q7-1-a-cpu" $drv --server-cpus 0-7 --client-cpus 8-11 --cells select-pk:10000,update-lit:1000
  close_arm "q7-4-a-cpu" $drv --server-cpus 0-7 --client-cpus 8 --cells select-pk:10000,update-lit:1000
}
round_trip() {  # warehouses added-us first-engine second-engine
  local e d
  for e in $3 $4; do
    d=group; [ $e = pg ] && d=-
    FN_NS=1 FN_ASH=1 FN_RTT_US=$2 cell "w$1-rtt$2-$e" $e 4 32 $1 $d 30
  done
}
case "$stage" in
s1) cell "check-w8" kds 4 8 8 group 10; cell "check-w32" kds 4 8 32 group 10
    cell "check-w32-relaxed" kds 4 8 32 relaxed 10; cell "check-w32-pg" pg 4 8 32 - 10 ;;
s2) floor 4 ;;
s3) floor 8 ;;
s4) cell "rA16-strace" kds 16 8 8 relaxed 40 strace; cell "idle16-strace" kds 16 8 8 relaxed 40 idle ;;
s4a) cell "rA16-perf" kds 16 8 8 relaxed 40 perf; cell "idle16-perf" kds 16 8 8 relaxed 10 idleperf ;;
s1a) close_aa ;;
s3a) round_trip 8 0 kds pg; round_trip 8 200 pg kds; round_trip 8 600 kds pg
     round_trip 32 0 pg kds; round_trip 32 200 kds pg ;;
*) echo "unknown stage $stage" >&2; exit 2 ;;
esac
echo "ended $(date -u +%FT%TZ)" > "$root/stage.done"
