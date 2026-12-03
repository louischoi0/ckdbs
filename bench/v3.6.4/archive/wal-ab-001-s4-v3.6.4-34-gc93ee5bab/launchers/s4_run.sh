#!/bin/bash
# s4_run.sh <run-dir> <seconds-allowed>
# WAL-AB-001-S4's one pass (instructions/v3.6.0/workorder-wal-ab-001-recycled-segment-body.md,
# section 6; plan.md beside this file, written before any cell): GE's cell
# (bench/v3.6.2/archive/ge/cell.sh, unmodified: eqbench scenario 5, 32 terminals, 8 warehouses,
# a 30 s window, the server on CPUs 0..cores-1, the harness on 16-23, ash_interval_ms = 100)
# over six groups. GF-S1's launcher (bench/v3.6.2/archive/gf/s1/launchers/s1_run.sh) with its
# arms replaced: before each group the lone syncer's probe (GF's s1_probe.sh; under 33,000
# syncs in 6 s: 75 s and again, once); before each cell the time gate: a cell that would end
# past <seconds-allowed> is cut and named in `progress`, with every cell after it.
#   A   bin-a, the order's opening commit (1c4edbfe8)
#   B   bin-b, c93ee5bab built with -DKDS_WAL_SEGMENT_POOL=ON
# Beside each cell: the block device's 1 Hz row (devsample.py) and a 1 Hz count of *.body files
# in the cell's wal_dir, its maximum kept in <tag>.poolfiles (H7).
# The 60 s watchdog writes `watchdog`; every server is killed by cell.sh, by its own pid.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip
GE=$REPO/bench/v3.6.2/archive/ge
RUN=$1; ALLOW=$2
A=/home/ukjin/bench-runs/wal-ab-001/s4/bin-a
B=/home/ukjin/bench-runs/wal-ab-001/s4/bin-b
CELL_S=62
mkdir -p "$RUN"; rm -f "$RUN/finished" "$RUN/halt"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start (s4_run.sh, ${ALLOW}s allowed)"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
left() { echo $(( ALLOW - ( $(date +%s) - t0 ) )); }
probe() {
  for try in 1 2; do
    /home/ukjin/bench-runs/gf/bin/s1_probe.sh "$RUN/probe.txt"
    n=$(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/')
    say "probe before $1: $n syncs in 6 s"
    [ "$n" -ge 33000 ] && return 0
    [ "$try" = 2 ] && { say "probe before $1: the device is still slow; the group runs and says so"; return 0; }
    [ "$(left)" -lt $(( 75 + CELL_S )) ] && { say "probe before $1: slow, and no time to wait; the group runs and says so"; return 0; }
    sleep 75
  done
}
cell() {  # tag arm cores durability
  tag=$1 arm=$2 cores=$3 dur=$4
  if [ "$(left)" -lt "$CELL_S" ]; then say "CUT $tag ($arm, $cores cores, $dur): $(left)s left"; return 0; fi
  say "cell $tag"
  rm -f "$RUN/$tag.stop" "$RUN/$tag.dev.jsonl" "$RUN/$tag.poolfiles"
  case "$arm" in
    A) bin=$A ;;
    B) bin=$B ;;
    *) say "unknown arm $arm"; return 1 ;;
  esac
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$tag.dev.jsonl" "$RUN/$tag.stop" nvme0n1 &
  dp=$!
  ( max=0; seen=0
    while [ ! -f "$RUN/$tag.stop" ]; do
      n=$(ls "$RUN/$tag/data/kds.db.wal/" 2>/dev/null | grep -c '\.body$')
      [ -d "$RUN/$tag/data/kds.db.wal" ] && seen=$((seen + 1))
      [ "$n" -gt "$max" ] && max=$n
      sleep 1
    done
    echo "max_pool_files=$max polls_with_wal_dir=$seen" > "$RUN/$tag.poolfiles" ) &
  pp=$!
  "$GE/cell.sh" "$RUN" "$tag" "$bin" "$cores" 32 8 "$dur" 30 > "$RUN/$tag.log" 2>&1
  touch "$RUN/$tag.stop"; wait "$dp" 2>/dev/null; wait "$pp" 2>/dev/null; rm -f "$RUN/$tag.stop"
  echo "$tag $arm $cores $dur" >> "$RUN/cells.txt"
  say "cell $tag $(cat "$RUN/$tag/rc" 2>/dev/null) $(cat "$RUN/$tag/FAIL" 2>/dev/null) $(cat "$RUN/$tag.poolfiles" 2>/dev/null)"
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
group c1  1 group   c1-a1:A c1-b:B c1-a2:A &&
group c2  2 group   c2-a1:A c2-b:B c2-a2:A &&
group c4  4 group   c4-a1:A c4-b:B c4-a2:A &&
group c8  8 group   c8-a1:A c8-b:B c8-a2:A &&
group c4s 4 strict  c4s-a:A c4s-b:B &&
group c4r 4 relaxed c4r-a:A c4r-b:B
say "end ($(( $(date +%s) - t0 ))s)"
touch "$RUN/finished"
kill "$wd" 2>/dev/null
