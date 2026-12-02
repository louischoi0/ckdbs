#!/bin/bash
# GF-S0: the arm's refusal (GE-S3, "The arm's refusal: a recycled body is read
# as the log"), reproduced with the arm's own binary and traced by the
# recovery line of each start.
#
#   refusal_repro.sh <arm-bin-dir> <base-bin-dir> <tools-dir> [run-root]
#
# Three starts, each of a fresh data file in a fresh directory:
#   one    the arm, its pool holding one zeroed 64 MiB file: segment 0's body
#          is that file. A table is created and <ROWS> rows are inserted, so
#          the log passes the point a fresh start ends at. Stopped by SIGTERM.
#   two    the arm again, the same pool: segment 0's body is the same inode,
#          which now holds start one's log under a rewritten header.
#   three  the base binary, no pool: the control.
# Every server is this script's own, started on port 15931 and killed by the
# pid recorded for it; nothing is killed by name.
set -u
ARM=$1; BASE=$2; TOOLS=$3; RUN=${4:-/home/ukjin/bench-runs/gf/s0/refusal}
HERE=$(cd "$(dirname "$0")" && pwd)
PORT=15931; ROWS=${ROWS:-4000}
rm -rf "$RUN"; mkdir -p "$RUN/pool"
say() { echo "$(date -u +%T) $*" | tee -a "$RUN/progress"; }
held() { ss -ltn | awk '{print $4}' | grep -qE "[:.]$PORT\$"; }
held && { say "port $PORT is held; not run"; exit 1; }
df -T "$RUN" | tail -1 > "$RUN/device.txt"
sha256sum "$ARM/kds_server" "$BASE/kds_server" > "$RUN/binaries.txt"
dd if=/dev/zero of="$RUN/pool/ge-pool-0.body" bs=1M count=64 conv=fsync 2> /dev/null
say "pool: one file, inode $(stat -c %i "$RUN/pool/ge-pool-0.body")"

start() {  # tag bin pooled(1|0); leaves $pid, returns 0 when listening
  local d=$RUN/$1; mkdir -p "$d/data"
  { echo "data_file = $d/data/kds.db"; echo "cores = 2"; echo "port = $PORT"; echo "durability = group"
    echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = info"; echo "buffer_pool_frames = 16384"; } > "$d/kds.conf"
  if [ "$3" = 1 ]; then
    KDS_GE_BODY_POOL_DIR="$RUN/pool" KDS_GE_BODY_LOG="$d/bodies" "$2/kds_server" --config "$d/kds.conf" > "$d/stdout.log" 2>&1 &
  else
    KDS_GE_BODY_LOG="$d/bodies" "$2/kds_server" --config "$d/kds.conf" > "$d/stdout.log" 2>&1 &
  fi
  pid=$!; echo "$pid" > "$d/server.pid"
  for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/$PORT) 2>/dev/null && return 0; kill -0 "$pid" 2>/dev/null || return 1; sleep 0.2; done
  return 1
}
stop() {  # tag
  kill -TERM "$pid" 2>/dev/null
  for _ in $(seq 1 100); do kill -0 "$pid" 2>/dev/null || break; sleep 0.1; done
  kill -9 "$pid" 2>/dev/null; wait "$pid" 2>/dev/null
  say "$1: stopped, rc $?"
}
report() {  # tag
  local d=$RUN/$1
  say "$1: bodies: $(tr '\n' ';' < "$d/bodies" 2>/dev/null | sed "s#$RUN/##g")"
  find "$d" -name 'wal-0-*' | sort | while read -r f; do say "$1: left ${f#"$RUN"/} inode $(stat -c %i "$f") links $(stat -c %h "$f")"; done
  say "$1: stdout: $(head -3 "$d/stdout.log" | tr '\n' ' ')"
  grep -h "recovery\|startup\|refus" "$d/data/kds.log" 2>/dev/null | sed "s#$RUN/##g" | head -12 | while read -r l; do say "$1: log: $l"; done
}

if start one "$ARM" 1; then
  say "one: listening"
  python3 -I "$HERE/refusal_load.py" "$PORT" "$TOOLS" "$ROWS" > "$RUN/one/load.txt" 2>&1
  say "one: load: $(tr '\n' ' ' < "$RUN/one/load.txt" | cut -c1-600)"
  stop one
else
  say "one: did not listen"; kill -9 "$pid" 2>/dev/null
fi
report one

if start two "$ARM" 1; then say "two: listening (no refusal)"; stop two; else say "two: did not listen"; kill -9 "$pid" 2>/dev/null; wait "$pid" 2>/dev/null; fi
report two

if start three "$BASE" 0; then say "three: listening"; stop three; else say "three: did not listen"; kill -9 "$pid" 2>/dev/null; fi
report three
say "done"
