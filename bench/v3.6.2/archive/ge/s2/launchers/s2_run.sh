#!/bin/bash
# GE-S2's measurement, one pass: the microbenchmarks, then the cells.
# Progress goes to $RUN/progress, a line a step (the watchdog polls it).
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
GE=$REPO/bench/v3.6.2/archive/ge
RUN=/home/ukjin/bench-runs/ge/s2
BIN=/home/ukjin/bench-runs/ge/bin-s1
mkdir -p "$RUN/micro"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start"
# H4 and H5 on the shared device, the appender on a harness CPU, the syncers on P-cores.
for spec in "4096 200" "16384 200" "4096 0"; do
  set -- $spec
  say "micro write=$1 gap=$2"
  taskset -c 0-7 /home/ukjin/bench-runs/ge/bin/syncbench "$RUN/micro" 6 "$1" "$2" >> "$RUN/micro/shared.jsonl" 2>> "$RUN/micro/err"
done
say "micro done $(( $(date +%s) - t0 ))s"
cell() {  # tag cores terminals mode waldir
  say "cell $1"
  "$GE/cell.sh" "$RUN" "$1" "$BIN" "$2" "$3" 8 group 30 "${4:-}" "${5:-}" > "$RUN/$1.log" 2>&1
  say "cell $1 $(cat "$RUN/$1/rc" 2>/dev/null)"
}
cell c4-t32-a 4 32
cell c4-t32-floor 4 32 "" /dev/shm/ge-c4-t32
cell c4-t32-b 4 32
cell c8-t32-a 8 32
cell c8-t32-floor 8 32 "" /dev/shm/ge-c8-t32
cell c8-t32-b 8 32
cell c1-t32-a 1 32
cell c1-t32-wcpu 1 32 wcpu
cell c1-t32-b 1 32
cell c1-t32-floor 1 32 "" /dev/shm/ge-c1-t32
cell c4-t8-a 4 8
say "done $(( $(date +%s) - t0 ))s"
