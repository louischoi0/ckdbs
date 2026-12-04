#!/bin/bash
# s3_run.sh <run-dir> <seconds-allowed>
# WAL-AB-002-S3 (instructions/v3.6.0/workorder-wal-ab-002-pool-read-on-a-fixed-device.md, section 6),
# method DEV-GATED (Q2 (b) adopted under auto gate: DEV-FIXED's root command is refused in the
# runner's session and H1, which gates it, is unrun). Cut to the stage budget:
#   1. S2's owed smoke (smoke.py) with B' at 2 cores and at 4 cores - correctness of the #ifdef
#      path and of the read against a real server; not a measurement.
#   2. GE's cell (bench/v3.6.2/archive/ge/cell.sh, unmodified: eqbench scenario 5, 32 terminals,
#      8 warehouses, a 30 s window, `group`, server on CPUs 0..cores-1, harness on 16-23,
#      ash_interval_ms = 100), WAL-AB-001-S5's s5side.py (warm = 0) and devsample.py beside it.
#      Order: c4 A, B', A; then c2 B', A.  A = bin-a (pool off), B' = bin-bp (pool on), one commit.
# DEV-GATED's gate before every cell: 90 s idle, then the lone-syncer probe (GF's s1_probe.sh);
# the cell starts at >= 73,332 syncs in 6 s (90 % of the rested 81,480, CLAUDE.md 2026-12-03);
# below it, 60 s more idle and one re-probe; still below, the cell runs marked UNGATED.
# A cell that would end past <seconds-allowed> is cut and named in `progress`.
set -u
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-wal-ab-002
GE=$REPO/bench/v3.6.2/archive/ge
S3=/home/ukjin/bench-runs/wal-ab-002/s3
SIDE=/home/ukjin/bench-runs/wal-ab-001/s5/s5side.py
RUN=$1; ALLOW=$2
A=$S3/bin-a; BP=$S3/bin-bp
GATE=73332; CELL_S=85
mkdir -p "$RUN"; rm -f "$RUN/finished" "$RUN/halt"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start (s3_run.sh, ${ALLOW}s allowed)"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
left() { echo $(( ALLOW - ( $(date +%s) - t0 ) )); }
probe() {
  /home/ukjin/bench-runs/gf/bin/s1_probe.sh "$RUN/probe.txt"
  tail -1 "$RUN/probe.txt" | sed -E 's/.*syncer: ([0-9]+) syncs.*/\1/'
}
gate() {  # tag -> sets GATED
  sleep 90; n=$(probe); say "probe before $1 after 90 s idle: $n syncs in 6 s (gate $GATE)"
  GATED=yes
  if [ "$n" -lt "$GATE" ]; then
    sleep 60; n=$(probe); say "re-probe before $1 after 60 s more: $n"
    [ "$n" -lt "$GATE" ] && GATED=no
  fi
}
cell() {  # tag arm cores
  tag=$1 arm=$2 cores=$3
  [ -f "$RUN/halt" ] && { say "halt asked; stopping before $tag"; return 1; }
  if [ "$(left)" -lt $(( CELL_S + 96 )) ]; then say "CUT $tag ($arm, $cores cores): $(left)s left"; return 0; fi
  case "$arm" in A) bin=$A ;; BP) bin=$BP ;; *) say "unknown arm $arm"; return 1 ;; esac
  gate "$tag"
  say "cell $tag gated=$GATED"
  rm -f "$RUN/$tag.stop"
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$tag.dev.jsonl" "$RUN/$tag.stop" nvme0n1 &
  dp=$!
  taskset -c 16-23 python3 -I "$SIDE" "$RUN/$tag" 15873 "$RUN/$tag.stop" "$REPO/tools" 0 nvme0n1 2> "$RUN/$tag.side.err" &
  sp=$!
  "$GE/cell.sh" "$RUN" "$tag" "$bin" "$cores" 32 8 group 30 > "$RUN/$tag.log" 2>&1
  touch "$RUN/$tag.stop"; wait "$dp" 2>/dev/null; wait "$sp" 2>/dev/null; rm -f "$RUN/$tag.stop"
  [ -s "$RUN/$tag.side.err" ] || rm -f "$RUN/$tag.side.err"
  echo "$tag $arm $cores group gated=$GATED" >> "$RUN/cells.txt"
  say "cell $tag $(cat "$RUN/$tag/rc" 2>/dev/null) $(cat "$RUN/$tag/FAIL" 2>/dev/null) side=$(wc -l < "$RUN/$tag.side.jsonl" 2>/dev/null) lines"
}
for c in 2 4; do
  say "smoke B' at $c cores"
  timeout 240 taskset -c 0-$((c - 1)) python3 -I "$S3/smoke/smoke.py" "$BP/kds_server" "$c" > "$RUN/smoke-c$c.json" 2> "$RUN/smoke-c$c.err"
  say "smoke B' at $c cores rc=$?"
  pkill -9 -f "$BP/kds_server --config $S3/smoke/data" 2>/dev/null
done
cell c4-a1 A 4 && cell c4-bp BP 4 && cell c4-a2 A 4 && cell c2-bp BP 2 && cell c2-a A 2
say "end ($(( $(date +%s) - t0 ))s)"
touch "$RUN/finished"
kill "$wd" 2>/dev/null
