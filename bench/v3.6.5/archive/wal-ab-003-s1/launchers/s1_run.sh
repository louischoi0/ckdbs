#!/bin/bash
# s1_run.sh <run-dir> <seconds-allowed> [levels...]
# WAL-AB-003-S1 (instructions/v3.6.0/workorder-wal-ab-003-dev-fixed-levels.md, section 4):
# WAL-AB-002-S3's arms under method DEV-FIXED, cache mode `wt` (WAL-AB-002 Q8 (a)).
# At each level (default L0 L100 L1000, in that order) four cells at 4 cores, the arms turned:
#   A, B', A, B'   (A = bin-a, the pool off; B' = bin-bp, the pool on; one commit, 7c5b194c4)
# Each cell on a device made new (`kds-devfixed up <level> wt`, R2), its read-back kept in
# devices.txt, flushprobe.py's 500 syncs on that device before the cell; then GE's cell
# (bench/v3.6.2/archive/ge/cell.sh, unmodified: eqbench scenario 5, 32 terminals, 8 warehouses,
# `group`, a 30 s window, server on CPUs 0-3, harness on 16-23, ash_interval_ms = 100) with the
# log and the data file on the device, devsample.py and WAL-AB-001-S5's s5side.py (warm = 0)
# beside it. A cell that would end past <seconds-allowed> is cut and named in `progress`.
# Run under the host's measurement lock:  mlock measure -- s1_run.sh <run-dir> 1500
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../../../.." && pwd)
GE=$REPO/bench/v3.6.2/archive/ge
RIG=$REPO/bench/v3.6.5/archive/wal-ab-002-s0/rig
S3=/home/ukjin/bench-runs/wal-ab-002/s3
SIDE=/home/ukjin/bench-runs/wal-ab-001/s5/s5side.py
MNT=/mnt/kds-devfixed
DEVFIXED="sudo -n /usr/local/sbin/kds-devfixed"
RUN=$1; ALLOW=$2; shift 2
LEVELS=${*:-L100 L1000}   # L0 only when named: H1 does not hold there (WAL-AB-003-S0, Q3)
CELL_S=95
mkdir -p "$RUN"; rm -f "$RUN/finished" "$RUN/halt"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
left() { echo $(( ALLOW - ( $(date +%s) - t0 ) )); }
say "start (s1_run.sh, ${ALLOW}s allowed, levels $LEVELS)"
sha256sum "$S3/bin-a/kds_server" "$S3/bin-bp/kds_server" "$S3/bin-a/eqbench" /usr/local/sbin/kds-devfixed > "$RUN/binaries-sha256.txt"
cat "$S3/bin-a/describe.txt" "$S3/bin-bp/describe.txt" > "$RUN/binaries-describe.txt"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
trap 'touch "$RUN/finished"; kill "$wd" 2>/dev/null; $DEVFIXED down > /dev/null 2>&1' EXIT
busy() { pgrep -x "cc1plus|cc1|as|collect2|ld|ld\..*|mold|clang.*|ctest|kds_tests|ckdbs-sim.*|gmake|make|ninja" > /dev/null; }
cell() {  # tag arm level
  tag=$1 arm=$2 level=$3
  [ -f "$RUN/halt" ] && { say "halt asked; stopping before $tag"; return 1; }
  if [ "$(left)" -lt "$CELL_S" ]; then say "CUT $tag ($arm, $level): $(left)s left"; return 0; fi
  case "$arm" in A) bin=$S3/bin-a ;; BP) bin=$S3/bin-bp ;; *) say "unknown arm $arm"; return 1 ;; esac
  # The lock does not stop a build started outside it (2026-12-04 00:47 UTC, a `cmake --build -j24`
  # beside l100-a1): wait up to 300 s for no compiler, build or test process, matched by process
  # name only - a command line naming `cmake --build` is also a build still waiting on the lock
  # (run2's l100-bp2 waited out 300 s on one); past that the cell runs and `progress` says so.
  for _ in $(seq 1 60); do busy || break; sleep 5; done
  busy && say "$tag: a build or test process still runs after 300 s; the cell runs beside it"
  st=$($DEVFIXED up "$level" wt 2>&1) || { say "$tag: up failed: $st"; return 0; }
  echo "$tag $st" >> "$RUN/devices.txt"
  dev=$(echo "$st" | sed -nE 's/.*dev=\/dev\/([a-z0-9]+) .*/\1/p')
  [ -n "$dev" ] || { say "$tag: no device in the read-back: $st"; $DEVFIXED down > /dev/null 2>&1; return 0; }
  taskset -c 16-23 python3 -I "$RIG/flushprobe.py" "$MNT" "$dev" 500 2>&1 | sed "s/^/$tag /" >> "$RUN/probes.txt"
  say "cell $tag ($arm, $level; $(grep "^$tag .*\"sync\"" "$RUN/probes.txt" | sed -E 's/.*"p50": ([0-9.]+).*/probe p50 \1 us/'))"
  rm -f "$RUN/$tag.stop"
  taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$tag.dev.jsonl" "$RUN/$tag.stop" "$dev" &
  dp=$!
  taskset -c 16-23 python3 -I "$SIDE" "$RUN/$tag" 15873 "$RUN/$tag.stop" "$REPO/tools" 0 "$dev" 2> "$RUN/$tag.side.err" &
  sp=$!
  "$GE/cell.sh" "$RUN" "$tag" "$bin" 4 32 8 group 30 "" "$MNT/wal" "$MNT/data" > "$RUN/$tag.log" 2>&1
  touch "$RUN/$tag.stop"; wait "$dp" 2>/dev/null; wait "$sp" 2>/dev/null; rm -f "$RUN/$tag.stop"
  [ -s "$RUN/$tag.side.err" ] || rm -f "$RUN/$tag.side.err"
  $DEVFIXED status >> "$RUN/devices.txt" 2>&1
  $DEVFIXED down > /dev/null 2>&1
  echo "$tag $arm 4 group $level wt" >> "$RUN/cells.txt"
  say "cell $tag $(cat "$RUN/$tag/rc" 2>/dev/null) $(cat "$RUN/$tag/FAIL" 2>/dev/null) side=$(wc -l < "$RUN/$tag.side.jsonl" 2>/dev/null) lines"
}
for level in $LEVELS; do
  l=$(echo "$level" | tr 'A-Z' 'a-z')
  cell "$l-a1" A "$level" && cell "$l-bp1" BP "$level" && cell "$l-a2" A "$level" && cell "$l-bp2" BP "$level" || break
done
say "end ($(( $(date +%s) - t0 ))s)"
