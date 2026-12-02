#!/bin/bash
# GE-S3's measurement: GE-S1's binary (A, 3ddad5856) against the arm that
# takes its segment bodies from a pool zeroed before the load (B, 82713f502),
# interleaved A B B A at c4-t32 and c8-t32 and A B at c1-t32, the block
# device's counters beside each cell. Progress: $RUN/progress, a line a step;
# $RUN/watchdog, a line a minute from a watchdog that polls it.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
GE=$REPO/bench/v3.6.2/archive/ge
RUN=${1:-/home/ukjin/bench-runs/ge/s3}
A=/home/ukjin/bench-runs/ge/bin-s1
B=/home/ukjin/bench-runs/ge/bin-s3arm
POOL=40
mkdir -p "$RUN"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
cell() {  # tag bin cores terminals
  say "cell $1"
  rm -f "$RUN/$1.stop" "$RUN/$1.bodies"
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$1.dev.jsonl" "$RUN/$1.stop" nvme0n1 &
  dp=$!
  if [ "$2" = "$B" ]; then
    KDS_GE_BODY_POOL=$POOL KDS_GE_BODY_LOG="$RUN/$1.bodies" GE_START_WAIT=450 \
      "$GE/cell.sh" "$RUN" "$1" "$2" "$3" "$4" 8 group 30 > "$RUN/$1.log" 2>&1
  else
    KDS_GE_BODY_LOG="$RUN/$1.bodies" "$GE/cell.sh" "$RUN" "$1" "$2" "$3" "$4" 8 group 30 > "$RUN/$1.log" 2>&1
  fi
  touch "$RUN/$1.stop"; wait "$dp" 2>/dev/null; rm -f "$RUN/$1.stop"
  say "cell $1 $(cat "$RUN/$1/rc" 2>/dev/null) $(cat "$RUN/$1/FAIL" 2>/dev/null)"
}
for spec in ${CELLS:-"c4-t32-a1:A:4" "c4-t32-b1:B:4" "c4-t32-b2:B:4" "c4-t32-a2:A:4" "c8-t32-a1:A:8" "c8-t32-b1:B:8" "c8-t32-b2:B:8" "c8-t32-a2:A:8" "c1-t32-a1:A:1" "c1-t32-b1:B:1"}; do
  IFS=: read -r tag arm cores <<< "$spec"
  bin=$A; [ "$arm" = B ] && bin=$B
  cell "$tag" "$bin" "$cores" 32
done
say "done $(( $(date +%s) - t0 ))s"
touch "$RUN/finished"; kill "$wd" 2>/dev/null
