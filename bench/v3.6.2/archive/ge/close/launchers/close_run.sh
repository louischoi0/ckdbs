#!/bin/bash
# GE-S6, the close's A/B of GE's whole change to the server (GE-S1's counter):
# A = the commit GE opened from (5168f2ee3, bin-open), B = GE-S1's binary
# (3ddad5856, bin-s1; no build input changed after it). Scenario 5, group,
# 8 warehouses, 32 terminals, at 4 cores and at 1, interleaved so that over a
# cell's two pairs each arm once follows the other: A B, then B A.
# Both arms run GC's cell (bench/v3.5.3/archive/gc/cell.sh), whose sampler asks
# only what both binaries answer, so the arms are sampled alike.
# Before each cell the lone syncer's probe (GE-S3): under 33,000 syncs in 6 s
# the device is left idle 75 s and probed again, twice at most a cell.
# The budget: no wait and no cell is begun past CAP seconds; what that cuts is
# said in progress. Run under `mlock measure`; a 60 s watchdog beside it.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
GE=$REPO/bench/v3.6.2/archive/ge
CELL=$REPO/bench/v3.5.3/archive/gc/cell.sh
RUN=/home/ukjin/bench-runs/ge/close
A=/home/ukjin/bench-runs/ge/bin-open
B=/home/ukjin/bench-runs/ge/bin-s1
CAP=${CAP:-780}
mkdir -p "$RUN"; rm -f "$RUN/finished"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
el() { echo $(( $(date +%s) - t0 )); }
say "locked $(date +%s) (close_run.sh, cap ${CAP}s)"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
probe() {
  for try in 1 2 3; do
    /home/ukjin/bench-runs/ge/bin/s3_probe.sh "$RUN/probe.txt"
    n=$(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/')
    say "probe before $1: $n syncs in 6 s"
    [ "$n" -ge 33000 ] && return 0
    [ "$try" = 3 ] && { say "probe before $1: the device is still slow after two waits; the cell runs and says so"; return 0; }
    [ $(( $(el) + 81 )) -gt "$CAP" ] && { say "probe before $1: slow, and no wait fits the cap; the cell runs and says so"; return 0; }
    sleep 75
  done
}
cell() {  # tag bin cores
  if [ "$(el)" -gt "$CAP" ]; then say "CUT $1: past the cap at $(el)s"; return 0; fi
  probe "$1"
  if [ "$(el)" -gt "$CAP" ]; then say "CUT $1: past the cap at $(el)s"; return 0; fi
  say "cell $1"
  rm -f "$RUN/$1.stop" "$RUN/$1.dev.jsonl"
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$1.dev.jsonl" "$RUN/$1.stop" nvme0n1 &
  dp=$!
  bash "$CELL" "$RUN" "$1" "$2" "$3" 32 8 group 30 > "$RUN/$1.cell.log" 2>&1
  touch "$RUN/$1.stop"; wait "$dp" 2>/dev/null; rm -f "$RUN/$1.stop"
  say "cell $1 $(cat "$RUN/$1/rc" 2>/dev/null) $(cat "$RUN/$1/FAIL" 2>/dev/null)"
}
cell c4-t32-a1 "$A" 4
cell c4-t32-b1 "$B" 4
cell c1-t32-a1 "$A" 1
cell c1-t32-b1 "$B" 1
cell c4-t32-b2 "$B" 4
cell c4-t32-a2 "$A" 4
cell c1-t32-b2 "$B" 1
cell c1-t32-a2 "$A" 1
/home/ukjin/bench-runs/ge/bin/s3_probe.sh "$RUN/probe.txt"
say "probe at the end: $(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/') syncs in 6 s"
say "done $(el)s"
touch "$RUN/finished"; kill "$wd" 2>/dev/null
