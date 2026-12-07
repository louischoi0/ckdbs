#!/bin/bash
# spike.sh <run-dir> <secs> <tag>:<bin-dir>[:<conf-extra-file>]...
# A WAL-AF-001 spike (the order's Q8, R6): each named cell once, in the order given, each behind
# the DEV-GATED admission (90 s idle, then the lone syncer's probe at or above 73,332 syncs in
# 6 s, up to 6 tries 60 s apart; a cell whose gate fails is cut and named). `progress` is the
# watchdog's file: a line when anything begins or ends. `finished` when the script is through.
set -u
RUN=$1; SECS=$2; shift 2
HERE=$(cd "$(dirname "$0")" && pwd)
mkdir -p "$RUN"; rm -f "$RUN/finished"
say() { echo "$(date -u +%T) $*" >> "$RUN/progress"; }
say "start: $*"
# The 60 s watchdog: the age of `progress`, a line a minute; over 300 s with nothing new is an orphan.
( while [ ! -f "$RUN/finished" ]; do
    for _ in $(seq 1 60); do [ -f "$RUN/finished" ] && exit 0; sleep 1; done
    age=$(( $(date +%s) - $(stat -c %Y "$RUN/progress") ))
    echo "$(date -u +%T) progress age ${age}s: $(tail -1 "$RUN/progress")" >> "$RUN/watchdog"
    [ "$age" -gt 300 ] && echo "$(date -u +%T) ORPHAN: no progress for ${age}s" >> "$RUN/watchdog"
  done ) > /dev/null 2>&1 &
for spec in "$@"; do
  IFS=: read -r tag bin extra <<< "$spec"
  say "gate before $tag"
  if ! /home/ukjin/bench-runs/wal-ad-002/bin/gate.sh "$RUN/probe.txt"; then say "CUT $tag: the gate did not admit"; continue; fi
  say "cell $tag ($(tail -2 "$RUN/probe.txt" | head -1 | cut -c1-70))"
  "$HERE/cell.sh" "$RUN" "$tag" "$bin" "$SECS" "$extra" > "$RUN/$tag.log" 2>&1
  say "cell $tag ended: $(cat "$RUN/$tag/rc" 2>/dev/null) $(cat "$RUN/$tag/FAIL" 2>/dev/null)"
done
say "finished"
touch "$RUN/finished"
