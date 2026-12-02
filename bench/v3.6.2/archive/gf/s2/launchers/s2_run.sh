#!/bin/bash
# s2_run.sh <run-dir> <seconds-allowed>
# GF-S2's one pass (instructions/v3.2.0/workorder-gf-segment-body-off-the-commits-sync.md, 5a's
# H1b, and GF-R8): GE's cell (bench/v3.6.2/archive/ge/cell.sh, unmodified: eqbench scenario 5,
# 32 terminals, 8 warehouses, a 30 s window, the server on CPU 0, the harness on 16-23,
# ash_interval_ms = 100) at one core and `group`, A against GE-S3's arm, in two placements of the
# WAL writer's thread: group c1w with cell.sh's mode `wcpu` (the writer on CPU 1) and group c1 as
# built (every thread on CPU 0). The order is plan.md's, written before any cell ran.
# Before EVERY cell the lone syncer's probe (s1_probe.sh; under 33,000 syncs in 6 s: 75 s and
# again, twice at most). Before each cell the time gate: a cell that would end past
# <seconds-allowed> is cut and named in `progress`, with every cell after it.
#   A     bin-a, the base binary (8a5b2fb88; this commit's build inputs)
#   arm   bin-s with KDS_GE_BODY_POOL_DIR (GE-S3's arm: a body by a hard link from the pool)
# The 60 s watchdog writes `watchdog`; every server is killed by cell.sh, by its own pid.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gf
GE=$REPO/bench/v3.6.2/archive/ge
RUN=$1; ALLOW=$2
A=/home/ukjin/bench-runs/gf/bin-a
S=/home/ukjin/bench-runs/gf/bin-s
POOL=/home/ukjin/bench-runs/gf/s1pool
CELL_S=64
mkdir -p "$RUN"; rm -f "$RUN/finished" "$RUN/halt"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start (s2_run.sh, ${ALLOW}s allowed)"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
left() { echo $(( ALLOW - ( $(date +%s) - t0 ) )); }
probe() {  # tag; the device's state before this cell, kept a line a probe in probe.txt
  for try in 1 2 3; do
    /home/ukjin/bench-runs/gf/bin/s1_probe.sh "$RUN/probe.txt"
    n=$(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/')
    say "probe before $1: $n syncs in 6 s"
    [ "$n" -ge 33000 ] && return 0
    [ "$try" = 3 ] && { say "SLOW $1: the device is still slow after two waits; the cell runs and says so"; return 0; }
    [ "$(left)" -lt $(( 75 + 8 + CELL_S )) ] && { say "SLOW $1: slow, and no time to wait; the cell runs and says so"; return 0; }
    sleep 75
  done
}
cell() {  # tag arm mode
  tag=$1 arm=$2 mode=$3
  [ -f "$RUN/halt" ] && { say "halt asked; stopping before $tag"; return 1; }
  if [ "$(left)" -lt $(( CELL_S + 8 )) ]; then say "CUT $tag ($arm, mode '${mode}'): $(left)s left"; return 0; fi
  probe "$tag"
  say "cell $tag"
  rm -f "$RUN/$tag.stop" "$RUN/$tag.bodies" "$RUN/$tag.dev.jsonl"
  bin=$S; pool=""
  case "$arm" in
    A) bin=$A ;;
    arm) pool=$POOL ;;
    *) say "unknown arm $arm"; return 1 ;;
  esac
  if [ -n "$pool" ]; then
    # As GE-S3's second pass and GF-S1: the first 64 KiB of every pooled body zeroed, so a mount
    # finds no record past a segment's header (40 writes of 64 KiB, each fdatasynced).
    for f in "$POOL"/ge-pool-*.body; do dd if=/dev/zero of="$f" bs=64k count=1 conv=notrunc,fdatasync 2> /dev/null; done
  fi
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$tag.dev.jsonl" "$RUN/$tag.stop" nvme0n1 &
  dp=$!
  env KDS_GE_BODY_LOG="$RUN/$tag.bodies" ${pool:+KDS_GE_BODY_POOL_DIR=$pool} \
    "$GE/cell.sh" "$RUN" "$tag" "$bin" 1 32 8 group 30 "$mode" > "$RUN/$tag.log" 2>&1
  touch "$RUN/$tag.stop"; wait "$dp" 2>/dev/null; rm -f "$RUN/$tag.stop"
  echo "$tag $arm 1 group" >> "$RUN/cells.txt"
  say "cell $tag $(cat "$RUN/$tag/rc" 2>/dev/null) $(cat "$RUN/$tag/FAIL" 2>/dev/null) $(tr '\n' ' ' < "$RUN/$tag/wcpu.txt" 2>/dev/null)"
  return 0
}
cell c1w-a1 A wcpu && cell c1w-arm1 arm wcpu && cell c1-a1 A "" && cell c1-arm1 arm "" &&
cell c1w-arm2 arm wcpu && cell c1w-a2 A wcpu && cell c1-arm2 arm "" && cell c1-a2 A "" &&
cell c1w-a3 A wcpu && cell c1w-arm3 arm wcpu && cell c1-a3 A "" && cell c1-arm3 arm ""
/home/ukjin/bench-runs/gf/bin/s1_probe.sh "$RUN/probe.txt"
say "probe at the end: $(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/') syncs in 6 s"
say "done $(( $(date +%s) - t0 ))s"
echo "$(date -u +%T) s2_run $(( $(date +%s) - t0 ))s" >> /home/ukjin/bench-runs/gf/s2/times.log
touch "$RUN/finished"; kill "$wd" 2>/dev/null
