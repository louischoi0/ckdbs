#!/bin/bash
# GE-S2's body pass: syncbench's lone syncer alone, then beside a thread that
# builds a 64 MiB file every two seconds the way the log's preparer builds the
# next segment's body; the device's counters beside both.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
GE=$REPO/bench/v3.6.2/archive/ge
RUN=/home/ukjin/bench-runs/ge/s2v
mkdir -p "$RUN/micro"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start"
{ date -u +%FT%TZ; cat /proc/loadavg; pgrep -a -f "cc1plus|cmake --build|ctest|kds_tests" | cut -c1-120 || echo "no build or test process"; } > "$RUN/host.txt"
taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/micro-paced.dev.jsonl" "$RUN/stop" nvme0n1 &
dp=$!
taskset -c 0-7 /home/ukjin/bench-runs/ge/bin/syncbench4 "$RUN/micro" 12 4096 200 paced >> "$RUN/micro/paced.jsonl" 2>> "$RUN/micro/err"
say "syncbench rc $?"
touch "$RUN/stop"; wait "$dp" 2>/dev/null; rm -f "$RUN/stop"
say "done $(( $(date +%s) - t0 ))s"
