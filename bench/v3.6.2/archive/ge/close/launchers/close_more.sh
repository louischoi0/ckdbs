#!/bin/bash
# GE-S6, after the perf pair was read (B's server CPU an operation 3.0 % under
# A's there, where the grid's two pairs read it 2.3 and 2.9 % over): two plain
# pairs more at 4 cores, B A then A B, the grid's cell unchanged (GC's cell,
# no perf), the probe before each cell. Run under `mlock measure`.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
GE=$REPO/bench/v3.6.2/archive/ge
CELL=$REPO/bench/v3.5.3/archive/gc/cell.sh
RUN=/home/ukjin/bench-runs/ge/close
A=/home/ukjin/bench-runs/ge/bin-open
B=/home/ukjin/bench-runs/ge/bin-s1
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "locked $(date +%s) (close_more.sh)"
cell() {  # tag bin
  /home/ukjin/bench-runs/ge/bin/s3_probe.sh "$RUN/probe.txt"
  say "probe before $1: $(tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/') syncs in 6 s"
  say "cell $1"
  rm -f "$RUN/$1.stop" "$RUN/$1.dev.jsonl"
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$1.dev.jsonl" "$RUN/$1.stop" nvme0n1 &
  dp=$!
  bash "$CELL" "$RUN" "$1" "$2" 4 32 8 group 30 > "$RUN/$1.cell.log" 2>&1
  touch "$RUN/$1.stop"; wait "$dp" 2>/dev/null; rm -f "$RUN/$1.stop"
  say "cell $1 $(cat "$RUN/$1/rc" 2>/dev/null) $(cat "$RUN/$1/FAIL" 2>/dev/null)"
}
cell c4-t32-b4 "$B"
cell c4-t32-a4 "$A"
cell c4-t32-a5 "$A"
cell c4-t32-b5 "$B"
say "done (two pairs more) $(( $(date +%s) - t0 ))s"
