#!/bin/bash
# s5_run.sh <run-dir> <seconds-allowed> [smoke]
# WAL-AB-001-S5's one pass (instructions/v3.6.0/workorder-wal-ab-001-recycled-segment-body.md,
# section 6; plan.md beside this file, written before any cell): GE's cell
# (bench/v3.6.2/archive/ge/cell.sh, unmodified: eqbench scenario 5, 32 terminals, 8 warehouses,
# a 30 s window, the server on CPUs 0..cores-1, the harness on 16-23, ash_interval_ms = 100),
# `group`, at 4 and 8 cores, two rounds. S4's launcher with a third arm and a reader beside
# each cell:
#   A   bin-a, the order's opening commit (1c4edbfe8)
#   B   bin-b, c93ee5bab built with -DKDS_WAL_SEGMENT_POOL=ON
#   W   bin-b, and s5side.py keeping the pool's bodies and the two newest segments in the page
#       cache (asked for five times a second, read whole once a second where short)
# Beside every cell: devsample.py's 1 Hz row of the block device, and s5side.py's 1 Hz line
# (the pool's counts from a session on core 0, every wal_dir file's bytes in the page cache,
# the device's reads). Before each group the lone syncer's probe (GF's s1_probe.sh; under
# 33,000 syncs in 6 s: 75 s and again, once); before each cell the time gate: a cell that
# would end past <seconds-allowed> is cut and named in `progress`, with every cell after it.
# The 60 s watchdog writes `watchdog`; every server is killed by cell.sh, by its own pid.
# `smoke`: one W cell of 8 s at 4 cores, to see the reader work; not a measurement.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip
GE=$REPO/bench/v3.6.2/archive/ge
S5=/home/ukjin/bench-runs/wal-ab-001/s5
RUN=$1; ALLOW=$2; MODE=${3:-}
A=/home/ukjin/bench-runs/wal-ab-001/s4/bin-a
B=/home/ukjin/bench-runs/wal-ab-001/s4/bin-b
CELL_S=80; SECS=30
[ "$MODE" = smoke ] && SECS=8
mkdir -p "$RUN"; rm -f "$RUN/finished" "$RUN/halt"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start (s5_run.sh, ${ALLOW}s allowed${MODE:+, $MODE})"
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
    [ "$(left)" -lt $(( 75 + 4 * CELL_S )) ] && { say "probe before $1: slow, and no time to wait; the group runs and says so"; return 0; }
    sleep 75
  done
}
cell() {  # tag arm cores
  tag=$1 arm=$2 cores=$3
  if [ "$(left)" -lt "$CELL_S" ]; then say "CUT $tag ($arm, $cores cores): $(left)s left"; return 0; fi
  say "cell $tag"
  rm -f "$RUN/$tag.stop" "$RUN/$tag.dev.jsonl" "$RUN/$tag.side.jsonl"
  case "$arm" in
    A) bin=$A; warm=0 ;;
    B) bin=$B; warm=0 ;;
    W) bin=$B; warm=1 ;;
    *) say "unknown arm $arm"; return 1 ;;
  esac
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$tag.dev.jsonl" "$RUN/$tag.stop" nvme0n1 &
  dp=$!
  taskset -c 16-23 python3 -I "$S5/s5side.py" "$RUN/$tag" 15873 "$RUN/$tag.stop" "$REPO/tools" "$warm" nvme0n1 2> "$RUN/$tag.side.err" &
  sp=$!
  "$GE/cell.sh" "$RUN" "$tag" "$bin" "$cores" 32 8 group "$SECS" > "$RUN/$tag.log" 2>&1
  touch "$RUN/$tag.stop"; wait "$dp" 2>/dev/null; wait "$sp" 2>/dev/null; rm -f "$RUN/$tag.stop"
  [ -s "$RUN/$tag.side.err" ] || rm -f "$RUN/$tag.side.err"
  echo "$tag $arm $cores group" >> "$RUN/cells.txt"
  say "cell $tag $(cat "$RUN/$tag/rc" 2>/dev/null) $(cat "$RUN/$tag/FAIL" 2>/dev/null) side=$(wc -l < "$RUN/$tag.side.jsonl" 2>/dev/null) lines"
  return 0
}
group() {  # name cores tag:arm ...
  name=$1 cores=$2; shift 2
  [ -f "$RUN/halt" ] && { say "halt asked; stopping before group $name"; return 1; }
  if [ "$(left)" -lt $(( CELL_S + 8 )) ]; then say "CUT group $name ($*): $(left)s left"; return 0; fi
  probe "$name"
  for spec in "$@"; do
    [ -f "$RUN/halt" ] && { say "halt asked; stopping before $spec"; return 1; }
    cell "${spec%:*}" "${spec#*:}" "$cores"
  done
}
if [ "$MODE" = smoke ]; then
  cell smoke-w W 4
else
  group r1c4 4 r1c4-a1:A r1c4-b:B r1c4-w:W r1c4-a2:A &&
  group r1c8 8 r1c8-a1:A r1c8-b:B r1c8-w:W r1c8-a2:A &&
  group r2c4 4 r2c4-a1:A r2c4-w:W r2c4-b:B r2c4-a2:A &&
  group r2c8 8 r2c8-a1:A r2c8-w:W r2c8-b:B r2c8-a2:A
fi
say "end ($(( $(date +%s) - t0 ))s)"
touch "$RUN/finished"
kill "$wd" 2>/dev/null
