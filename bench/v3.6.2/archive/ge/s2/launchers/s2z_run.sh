#!/bin/bash
# GE-S2's "log alone on the device" arm: the data file on tmpfs, the log on
# the disk, so the device carries the log and nothing of the data file (H1).
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
GE=$REPO/bench/v3.6.2/archive/ge
RUN=/home/ukjin/bench-runs/ge/s2z
BIN=/home/ukjin/bench-runs/ge/bin-s1
mkdir -p "$RUN"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start"
cell() {  # tag cores terminals
  say "cell $1"
  rm -f "$RUN/$1.stop"
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$1.dev.jsonl" "$RUN/$1.stop" nvme0n1 &
  dp=$!
  "$GE/cell.sh" "$RUN" "$1" "$BIN" "$2" "$3" 8 group 30 "" "$RUN/$1-wal" "/dev/shm/ge-$1-data" > "$RUN/$1.log" 2>&1
  touch "$RUN/$1.stop"; wait "$dp" 2>/dev/null; rm -f "$RUN/$1.stop"
  say "cell $1 $(cat "$RUN/$1/rc" 2>/dev/null)"
}
cell c4-t32-logalone 4 32
cell c8-t32-logalone 8 32
cell c1-t32-logalone 1 32
say "done $(( $(date +%s) - t0 ))s"
