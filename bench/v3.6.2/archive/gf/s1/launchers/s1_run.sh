#!/bin/bash
# s1_run.sh <run-dir> <seconds-allowed>
# GF-S1's one pass (instructions/v3.2.0/workorder-gf-segment-body-off-the-commits-sync.md,
# section 6 and GF-R8): GE's cell (bench/v3.6.2/archive/ge/cell.sh, unmodified: eqbench scenario
# 5, 32 terminals, 8 warehouses, a 30 s window, the server on CPUs 0..cores-1, the harness on
# 16-23, ash_interval_ms = 100) over five groups, in the order written in plan.md before any
# cell ran. Before each group the lone syncer's probe (s1_probe.sh; under 33,000 syncs in 6 s:
# 75 s and again, twice at most). Before each cell the time gate: a cell that would end past
# <seconds-allowed> is cut and named in `progress`, with every cell after it.
#   A     bin-a, the base binary of the stage (8a5b2fb88)
#   arm   bin-s with KDS_GE_BODY_POOL_DIR (GE-S3's arm: a body by a hard link from the pool)
#   aw    bin-s with KDS_GF_NO_INLINE_SYNC (the base's build, every sync the writer's)
#   armw  bin-s with both
#   p     bin-s with KDS_GF_PACE=datasync (an fdatasync after each 1 MiB of the body)
# The 60 s watchdog writes `watchdog`; every server is killed by cell.sh, by its own pid.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-gf
GE=$REPO/bench/v3.6.2/archive/ge
RUN=$1; ALLOW=$2
A=/home/ukjin/bench-runs/gf/bin-a
S=/home/ukjin/bench-runs/gf/bin-s
POOL=/home/ukjin/bench-runs/gf/s1pool
CELL_S=62
mkdir -p "$RUN"; rm -f "$RUN/finished" "$RUN/halt"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start (s1_run.sh, ${ALLOW}s allowed)"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
left() { echo $(( ALLOW - ( $(date +%s) - t0 ) )); }
probe() {
  for try in 1 2 3; do
    /home/ukjin/bench-runs/gf/bin/s1_probe.sh "$RUN/probe.txt"
    n=$(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/')
    say "probe before $1: $n syncs in 6 s"
    [ "$n" -ge 33000 ] && return 0
    [ "$try" = 3 ] && { say "probe before $1: the device is still slow; the group runs and says so"; return 0; }
    [ "$(left)" -lt $(( 75 + CELL_S )) ] && { say "probe before $1: slow, and no time to wait; the group runs and says so"; return 0; }
    sleep 75
  done
}
cell() {  # tag arm cores durability
  tag=$1 arm=$2 cores=$3 dur=$4
  if [ "$(left)" -lt "$CELL_S" ]; then say "CUT $tag ($arm, $cores cores, $dur): $(left)s left"; return 0; fi
  say "cell $tag"
  rm -f "$RUN/$tag.stop" "$RUN/$tag.bodies" "$RUN/$tag.dev.jsonl"
  bin=$S; pool=""; noin=""; pace=""
  case "$arm" in
    A) bin=$A ;;
    arm) pool=$POOL ;;
    aw) noin=1 ;;
    armw) pool=$POOL; noin=1 ;;
    p) pace=datasync ;;
    *) say "unknown arm $arm"; return 1 ;;
  esac
  if [ -n "$pool" ]; then
    # As GE-S3's second pass: the first 64 KiB of every pooled body zeroed, so a mount finds no
    # record past a segment's header (40 writes of 64 KiB, each fdatasynced).
    for f in "$POOL"/ge-pool-*.body; do dd if=/dev/zero of="$f" bs=64k count=1 conv=notrunc,fdatasync 2> /dev/null; done
  fi
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$tag.dev.jsonl" "$RUN/$tag.stop" nvme0n1 &
  dp=$!
  env KDS_GE_BODY_LOG="$RUN/$tag.bodies" \
    ${pool:+KDS_GE_BODY_POOL_DIR=$pool} ${noin:+KDS_GF_NO_INLINE_SYNC=1} ${pace:+KDS_GF_PACE=$pace} \
    "$GE/cell.sh" "$RUN" "$tag" "$bin" "$cores" 32 8 "$dur" 30 > "$RUN/$tag.log" 2>&1
  touch "$RUN/$tag.stop"; wait "$dp" 2>/dev/null; rm -f "$RUN/$tag.stop"
  echo "$tag $arm $cores $dur" >> "$RUN/cells.txt"
  say "cell $tag $(cat "$RUN/$tag/rc" 2>/dev/null) $(cat "$RUN/$tag/FAIL" 2>/dev/null)"
  return 0
}
group() {  # name cores durability tag:arm ...
  name=$1 cores=$2 dur=$3; shift 3
  [ -f "$RUN/halt" ] && { say "halt asked; stopping before group $name"; return 1; }
  if [ "$(left)" -lt $(( CELL_S + 8 )) ]; then say "CUT group $name ($*): $(left)s left"; return 0; fi
  probe "$name"
  for spec in "$@"; do
    [ -f "$RUN/halt" ] && { say "halt asked; stopping before $spec"; return 1; }
    cell "${spec%:*}" "${spec#*:}" "$cores" "$dur"
  done
}
group c1  1 group   c1-a1:A c1-arm:arm c1-aw:aw c1-armw:armw c1-a2:A c1-p:p &&
group c4  4 group   c4-a1:A c4-arm:arm c4-p:p c4-a2:A &&
group c8  8 group   c8-a1:A c8-arm:arm c8-p:p c8-a2:A &&
group c4s 4 strict  c4s-a1:A c4s-arm:arm c4s-a2:A c4s-p:p &&
group c4r 4 relaxed c4r-a1:A c4r-arm:arm c4r-a2:A c4r-p:p
/home/ukjin/bench-runs/gf/bin/s1_probe.sh "$RUN/probe.txt"
say "probe at the end: $(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/') syncs in 6 s"
say "done $(( $(date +%s) - t0 ))s"
echo "$(date -u +%T) s1_run $(( $(date +%s) - t0 ))s" >> /home/ukjin/bench-runs/gf/s1/times.log
touch "$RUN/finished"; kill "$wd" 2>/dev/null
