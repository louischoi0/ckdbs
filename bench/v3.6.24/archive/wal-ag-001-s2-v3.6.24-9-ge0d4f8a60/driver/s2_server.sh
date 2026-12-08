#!/bin/bash
# WAL-AG-001-S2: start one server for a cell, in the background.
# Usage: s2_server.sh <bin> <dir> <cores> <port> <text_port> <strace 0|1> [cpus]
# Writes <dir>/server.pid (the server's own pid, never found by name).
set -u
BIN=$1; D=$2; CORES=$3; PORT=$4; TPORT=$5; TRACE=$6; CPUS=${7:-}
rm -rf "$D"; mkdir -p "$D"
SRC=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ag-001-idle-checkpoint-skip/kds.conf.sample
sed -e "s|^data_file = .*|data_file = $D/kds.db|" \
    -e "s|^cores = .*|cores = $CORES|" \
    -e "s|^port = .*|port = $PORT|" \
    -e "s|^debug_text_port = .*|debug_text_port = $TPORT|" \
    -e "s|^checkpoint_skip_log_percent = .*||" \
    -e "s|^log_dir .*|log_dir = $D|" "$SRC" > "$D/kds.conf"
cd "$D"
PIN=()
[ -n "$CPUS" ] && PIN=(taskset -c "$CPUS")
if [ "$TRACE" = 1 ]; then
  "${PIN[@]}" strace -f -tt -y -o "$D/trace.txt" \
    -e trace=write,pwrite64,writev,pwritev,pwritev2,fsync,fdatasync,sync_file_range,rename,renameat,renameat2,unlink,unlinkat,ftruncate,fallocate \
    "$BIN" --config "$D/kds.conf" > "$D/stdout.txt" 2>&1 &
  SPID=$!
  for i in $(seq 1 100); do SRV=$(pgrep -P "$SPID" | head -1); [ -n "$SRV" ] && break; sleep 0.1; done
else
  "${PIN[@]}" "$BIN" --config "$D/kds.conf" > "$D/stdout.txt" 2>&1 &
  SRV=$!
fi
echo "$SRV" > "$D/server.pid"
for i in $(seq 1 100); do grep -q "listening" "$D/stdout.txt" 2>/dev/null && break; sleep 0.1; done
echo "started $SRV"
