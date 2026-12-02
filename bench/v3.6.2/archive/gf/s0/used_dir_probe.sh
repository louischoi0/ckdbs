#!/bin/bash
# GF-S0, the order's section 2 (b), "a fresh instance in a used directory":
# what the base binary (no pool, no arm) does today with a fresh data file
# whose log directory holds another instance's segments.
#
#   used_dir_probe.sh <base-bin-dir> <tools-dir> [run-root]
#
#   old    a fresh instance, one table and <ROWS> rows, stopped by SIGTERM.
#   fresh  a fresh data file, `wal_dir` naming old's log directory.
# Every server is this script's own, on port 15931, killed by its recorded pid.
set -u
BASE=$1; TOOLS=$2; RUN=${3:-/home/ukjin/bench-runs/gf/s0/useddir}
HERE=$(cd "$(dirname "$0")" && pwd)
PORT=15931; ROWS=${ROWS:-4000}
rm -rf "$RUN"; mkdir -p "$RUN"
say() { echo "$(date -u +%T) $*" | tee -a "$RUN/progress"; }
held() { ss -ltn | awk '{print $4}' | grep -qE "[:.]$PORT\$"; }
held && { say "port $PORT is held; not run"; exit 1; }
sha256sum "$BASE/kds_server" > "$RUN/binaries.txt"

start() {  # tag wal-dir-or-empty
  local d=$RUN/$1; mkdir -p "$d/data"
  { echo "data_file = $d/data/kds.db"; echo "cores = 2"; echo "port = $PORT"; echo "durability = group"
    echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = info"; echo "buffer_pool_frames = 16384"
    [ -n "$2" ] && echo "wal_dir = $2"; } > "$d/kds.conf"
  "$BASE/kds_server" --config "$d/kds.conf" > "$d/stdout.log" 2>&1 &
  pid=$!; echo "$pid" > "$d/server.pid"
  for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/$PORT) 2>/dev/null && return 0; kill -0 "$pid" 2>/dev/null || return 1; sleep 0.2; done
  return 1
}
stop() {
  kill -TERM "$pid" 2>/dev/null
  for _ in $(seq 1 100); do kill -0 "$pid" 2>/dev/null || break; sleep 0.1; done
  kill -9 "$pid" 2>/dev/null; wait "$pid" 2>/dev/null
}
report() {
  local d=$RUN/$1
  say "$1: stdout: $(head -3 "$d/stdout.log" | tr '\n' ' ' | sed "s#$RUN/##g")"
  grep -h "recovery\|startup\|refus" "$d/data/kds.log" 2>/dev/null | sed "s#$RUN/##g" | head -8 | while read -r l; do say "$1: log: $l"; done
}

if start old ""; then
  python3 -I "$HERE/refusal_load.py" "$PORT" "$TOOLS" "$ROWS" > "$RUN/old/load.txt" 2>&1
  say "old: load: $(tr '\n' ' ' < "$RUN/old/load.txt" | cut -c1-300)"
  stop
else
  say "old: did not listen"; kill -9 "$pid" 2>/dev/null
fi
report old

if start fresh "$RUN/old/data/kds.db.wal"; then
  say "fresh: listening on old's log directory"
  python3 -I "$HERE/used_dir_ask.py" "$PORT" "$TOOLS" > "$RUN/fresh/ask.txt" 2>&1
  say "fresh: ask: $(tr '\n' ' ' < "$RUN/fresh/ask.txt" | cut -c1-300)"
  stop
else
  say "fresh: did not listen"; kill -9 "$pid" 2>/dev/null; wait "$pid" 2>/dev/null
fi
report fresh
say "done"
