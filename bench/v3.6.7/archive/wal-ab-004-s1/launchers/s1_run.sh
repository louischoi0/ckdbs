#!/bin/bash
# s1_run.sh <run-dir> <seconds-allowed>
# WAL-AB-004-S1 (instructions/v3.6.0/workorder-wal-ab-004-pool-read-back-on-the-drive.md, section 4),
# method DEV-GATED (the operator's, 2026-12-04): WAL-AB-002-S3's cell on the host's NVMe, at 4 cores,
# the arms turned A, B', A, B', A, B' (A = bin-a, the pool off; B' = bin-bp, on; one commit, the
# worktree's HEAD, built by build.sh). Each cell: GE's cell (bench/v3.6.2/archive/ge/cell.sh,
# unmodified: eqbench scenario 5, 32 terminals, 8 warehouses, a 30 s window, `group`, server on
# CPUs 0-3, harness on 16-23, ash_interval_ms = 100), WAL-AB-001-S5's s5side.py (warm = 0: the
# wal directory's files with sizes, the device's reads, the pool's and the roll body's counts,
# once a second) and devsample.py beside it.
# DEV-GATED's gate before every cell (WAL-AB-002-S3's): 90 s idle, then the lone-syncer probe
# (GF's s1_probe.sh); the cell starts at >= 73,332 syncs in 6 s (90 % of the rested 81,480,
# CLAUDE.md 2026-12-03); below it, 60 s more idle and one re-probe; still below, the cell runs
# marked gated=no. Before the gate, WAL-AB-003-S1's quiet-host gate: up to 300 s for no compiler,
# build or test process, matched by process name.
# A cell that would end past <seconds-allowed> is cut and named in `progress`.
# Run under the host's measurement lock:  mlock measure -- s1_run.sh <run-dir> 1500
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../../../.." && pwd)
GE=$REPO/bench/v3.6.2/archive/ge
S1=/home/ukjin/bench-runs/wal-ab-004/s1
SIDE=/home/ukjin/bench-runs/wal-ab-001/s5/s5side.py
RUN=$1; ALLOW=$2
A=$S1/bin-a; BP=$S1/bin-bp
GATE=73332; CELL_S=85
mkdir -p "$RUN"; rm -f "$RUN/finished" "$RUN/halt"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
say "start (s1_run.sh, ${ALLOW}s allowed)"
sha256sum "$A/kds_server" "$BP/kds_server" "$A/eqbench" "$SIDE" > "$RUN/binaries-sha256.txt"
cat "$A/describe.txt" "$BP/describe.txt" > "$RUN/binaries-describe.txt"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
trap 'touch "$RUN/finished"; kill "$wd" 2>/dev/null' EXIT
left() { echo $(( ALLOW - ( $(date +%s) - t0 ) )); }
busy() { pgrep -x "cc1plus|cc1|as|collect2|ld|ld\..*|mold|clang.*|ctest|kds_tests|ckdbs-sim.*|gmake|make|ninja" > /dev/null; }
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
  for _ in $(seq 1 60); do busy || break; sleep 5; done
  busy && say "$tag: a build or test process still runs after 300 s; the cell runs beside it"
  gate "$tag"
  say "cell $tag ($arm) gated=$GATED"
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
cell c4-a1 A 4 && cell c4-bp1 BP 4 && cell c4-a2 A 4 && cell c4-bp2 BP 4 && cell c4-a3 A 4 && cell c4-bp3 BP 4
say "end ($(( $(date +%s) - t0 ))s)"
