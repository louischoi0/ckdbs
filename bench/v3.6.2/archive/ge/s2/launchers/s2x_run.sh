#!/bin/bash
# GE-S2's supplementary pass: the block device's own counters (devsample.py)
# beside an idle host, a lone syncer, the four H4 phases with their length
# histograms, and one c4-t32 cell.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
GE=$REPO/bench/v3.6.2/archive/ge
RUN=/home/ukjin/bench-runs/ge/s2x
BIN=/home/ukjin/bench-runs/ge/bin-s1
SB=/home/ukjin/bench-runs/ge/bin/syncbench2
mkdir -p "$RUN/micro"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
DEVPID=""
dev() {  # tag [pid-file]
  rm -f "$RUN/$1.stop"
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$1.dev.jsonl" "$RUN/$1.stop" nvme0n1 ${2:-} &
  DEVPID=$!
}
undev() { touch "$RUN/$1.stop"; wait "$DEVPID" 2>/dev/null; rm -f "$RUN/$1.stop"; }
host() { date -u +%FT%TZ; cat /proc/loadavg; pgrep -a -f "cc1plus|cmake --build|ctest|kds_tests" | cut -c1-120 || echo "no build or test process"; }
t0=$(date +%s)
say "start"
host > "$RUN/host.txt"
say "idle"; dev idle; sleep 20; undev idle
say "micro one"; dev micro-one
taskset -c 0-7 "$SB" "$RUN/micro" 20 4096 200 one >> "$RUN/micro/one.jsonl" 2>> "$RUN/micro/err"
undev micro-one
say "micro h4"; dev micro-h4
taskset -c 0-7 "$SB" "$RUN/micro" 8 4096 200 h4 >> "$RUN/micro/h4.jsonl" 2>> "$RUN/micro/err"
undev micro-h4
say "cell c4-t32-dev"; dev c4-t32-dev "$RUN/c4-t32-dev/server.pid"
"$GE/cell.sh" "$RUN" c4-t32-dev "$BIN" 4 32 8 group 30 > "$RUN/c4-t32-dev.log" 2>&1
undev c4-t32-dev
say "cell c4-t32-dev $(cat "$RUN/c4-t32-dev/rc" 2>/dev/null)"
host >> "$RUN/host.txt"
say "done $(( $(date +%s) - t0 ))s"
