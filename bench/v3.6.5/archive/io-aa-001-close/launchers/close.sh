#!/bin/bash
# close.sh <run-dir>: IO-AA-001-S5's close overhead A/B (CLAUDE.md step 3): opening commit 4377c407e
# (bin-o, S4's Release kds_server_O) against the closing build inputs 765451c59 (bin-c, S4's kds_server_S,
# disk_queue = thread, the default). Method DEV-TMPFS (log on /dev/shm, removed per cell; data file on disk).
# GE's cell.sh unmodified: scenario 5, 32 terminals, 8 warehouses, group, 30 s, 4 cores. Order O C O C C O.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-io-aa-001
S5=/home/ukjin/bench-runs/io-aa-001/s5; RUN=$1
GE=$REPO/bench/v3.6.2/archive/ge
mkdir -p "$RUN"; say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
say start
for x in ${CELLS:-o1:$S5/bin-o c1:$S5/bin-c o2:$S5/bin-o c2:$S5/bin-c c3:$S5/bin-c o3:$S5/bin-o}; do
  tag=${x%%:*} bin=${x#*:}
  say "cell $tag"
  "$GE/cell.sh" "$RUN" "$tag" "$bin" 4 32 8 group 30 "" "/dev/shm/kds-io-aa-$tag" > "$RUN/$tag.log" 2>&1
  say "cell $tag rc=$(cat $RUN/$tag/rc 2>/dev/null) $(cat $RUN/$tag/FAIL 2>/dev/null)"
done
say end; touch "$RUN/finished"
