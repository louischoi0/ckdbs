#!/bin/bash
# GE-S3, the one-core pair added after the review (GE-R4: a cell is run
# twice): B then A at c1-t32, so that over the two pairs each arm once
# follows the other. The pool (24 files) is made before, outside this
# script, and the device left idle; the lone syncer's probe before the pair
# (under 33,000 syncs: 75 s and again, three times at most) and after it.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
GE=$REPO/bench/v3.6.2/archive/ge
RUN=${1:-/home/ukjin/bench-runs/ge/s3b}
A=/home/ukjin/bench-runs/ge/bin-s1
B=/home/ukjin/bench-runs/ge/bin-s3arm2
POOL=/home/ukjin/bench-runs/ge/s3pool
rm -f "$RUN/finished" "$RUN/halt"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start (the one-core pair: s3d_run.sh)"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
probe() {
  for try in 1 2 3 4; do
    /home/ukjin/bench-runs/ge/bin/s3_probe.sh "$RUN/probe.txt"
    n=$(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/')
    say "probe before $1: $n syncs in 6 s"
    [ "$n" -ge 33000 ] && return 0
    [ "$try" = 4 ] && { say "probe before $1: the device is still slow; the group runs and says so"; return 0; }
    sleep 75
  done
}
cell() {  # tag bin cores terminals
  say "cell $1"
  rm -f "$RUN/$1.stop" "$RUN/$1.bodies" "$RUN/$1.dev.jsonl"
  if [ "$2" = "$B" ]; then
    for f in "$POOL"/ge-pool-*.body; do dd if=/dev/zero of="$f" bs=64k count=1 conv=notrunc,fdatasync 2> /dev/null; done
  fi
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$1.dev.jsonl" "$RUN/$1.stop" nvme0n1 &
  dp=$!
  if [ "$2" = "$B" ]; then
    KDS_GE_BODY_POOL_DIR=$POOL KDS_GE_BODY_LOG="$RUN/$1.bodies" \
      "$GE/cell.sh" "$RUN" "$1" "$2" "$3" "$4" 8 group 30 > "$RUN/$1.log" 2>&1
  else
    KDS_GE_BODY_LOG="$RUN/$1.bodies" "$GE/cell.sh" "$RUN" "$1" "$2" "$3" "$4" 8 group 30 > "$RUN/$1.log" 2>&1
  fi
  touch "$RUN/$1.stop"; wait "$dp" 2>/dev/null; rm -f "$RUN/$1.stop"
  say "cell $1 $(cat "$RUN/$1/rc" 2>/dev/null) $(cat "$RUN/$1/FAIL" 2>/dev/null)"
  [ -f "$RUN/$1/FAIL" ] && return 1
  return 0
}
probe c1
cell c1-t32-b2 "$B" 1 32 && cell c1-t32-a2 "$A" 1 32
probe end
say "done $(( $(date +%s) - t0 ))s"
touch "$RUN/finished"; kill "$wd" 2>/dev/null
