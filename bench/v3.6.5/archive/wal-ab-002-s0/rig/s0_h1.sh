#!/bin/bash
# s0_h1.sh <run-dir> <bin-dir> <seconds-allowed> [wt|wc] - WAL-AB-002-S0's H1 pass: is DEV-FIXED a
# method? 12 cells of arm A (the pool off) run back to back, 4 at each level in the order
# L0, L100, L1000, each on a device made new (`kds-devfixed up`, R2) with its read-back kept,
# and flushprobe.py's 500 syncs on that device before the cell. H1 holds if, at each level, the
# cells agree within 5 % in rate and in server CPU an operation, and every probe at a level
# reads within 5 % of that level's first (p50). GE's cell (bench/v3.6.2/archive/ge/cell.sh,
# unmodified: eqbench scenario 5, 32 terminals, 8 warehouses, `group`, 4 cores, a 30 s window,
# the server on CPUs 0-3, the harness on 16-23), with [wal-dir] and [data-dir] on the device.
# Run it under the host's measurement lock:
#   mlock measure -- s0_h1.sh <run-dir> <bin-dir> 1500
# The 60 s watchdog writes `watchdog`; a cell that would end past <seconds-allowed> is cut and
# named in `progress`. <bin-dir> holds kds_server and eqbench, copies (bench/README.md rule 3).
set -u
RUN=$1 BIN=$2 ALLOW=$3 CMODE=${4:-wt}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../../../.." && pwd)
GE=$REPO/bench/v3.6.2/archive/ge
MNT=/mnt/kds-devfixed
DEVFIXED="sudo -n /usr/local/sbin/kds-devfixed"
CELL_S=90; SECS=30
mkdir -p "$RUN"; rm -f "$RUN/finished"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
t0=$(date +%s)
left() { echo $(( ALLOW - ( $(date +%s) - t0 ) )); }
say "start (s0_h1.sh, ${ALLOW}s allowed, cache $CMODE, bin $BIN)"
sha256sum "$BIN/kds_server" "$BIN/eqbench" /usr/local/sbin/kds-devfixed > "$RUN/binaries-sha256.txt"
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 240 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
wd=$!
trap 'touch "$RUN/finished"; kill "$wd" 2>/dev/null; $DEVFIXED down > /dev/null 2>&1' EXIT
for level in L0 L100 L1000; do
  for i in 1 2 3 4; do
    tag=$level-a$i
    if [ "$(left)" -lt "$CELL_S" ]; then say "CUT $tag: $(left)s left"; continue; fi
    st=$($DEVFIXED up "$level" "$CMODE" 2>&1) || { say "$tag: up failed: $st"; continue; }
    echo "$tag $st" >> "$RUN/devices.txt"
    dev=$(echo "$st" | sed -nE 's/.*dev=\/dev\/([a-z0-9]+) .*/\1/p')
    [ -n "$dev" ] || { say "$tag: no device in the read-back: $st"; $DEVFIXED down > /dev/null 2>&1; continue; }
    taskset -c 16-23 python3 -I "$HERE/flushprobe.py" "$MNT" "$dev" 500 2>&1 | sed "s/^/$tag /" >> "$RUN/probes.txt"
    say "cell $tag ($(grep "^$tag .*\"sync\"" "$RUN/probes.txt" | sed -E 's/.*"p50": ([0-9.]+).*/probe p50 \1 us/'))"
    taskset -c 16-23 python3 -I "$GE/devsample.py" "$RUN/$tag.dev.jsonl" "$RUN/$tag.stop" "$dev" &
    dp=$!
    "$GE/cell.sh" "$RUN" "$tag" "$BIN" 4 32 8 group "$SECS" "" "$MNT/wal" "$MNT/data" > "$RUN/$tag.log" 2>&1
    touch "$RUN/$tag.stop"; wait "$dp" 2>/dev/null; rm -f "$RUN/$tag.stop"
    $DEVFIXED status >> "$RUN/devices.txt" 2>&1
    $DEVFIXED down > /dev/null 2>&1
    echo "$tag A 4 group $level $CMODE" >> "$RUN/cells.txt"
    say "cell $tag $(cat "$RUN/$tag/rc" 2>/dev/null) $(cat "$RUN/$tag/FAIL" 2>/dev/null)"
  done
done
say "end ($(( $(date +%s) - t0 ))s)"
