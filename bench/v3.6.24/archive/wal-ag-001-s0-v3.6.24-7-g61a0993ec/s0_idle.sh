#!/bin/bash
# WAL-AG-001-S0: an idle instance's writes and syncs, by file, under strace.
# Usage: s0_idle.sh <bin> <label> <cores> <port> <seconds>
set -u
BIN=$1; LABEL=$2; CORES=$3; PORT=$4; SECS=$5
D=$HOME/bench-runs/wal-ag-001/s0/$LABEL
rm -rf "$D"; mkdir -p "$D"
SRC=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ag-001-idle-checkpoint-skip/kds.conf.sample
sed -e "s|^data_file = .*|data_file = $D/kds.db|" \
    -e "s|^cores = .*|cores = $CORES|" \
    -e "s|^port = .*|port = $PORT|" \
    -e "s|^log_dir .*|log_dir = $D|" "$SRC" > "$D/kds.conf"
cd "$D"
strace -f -tt -y -o "$D/trace.txt" \
  -e trace=write,pwrite64,writev,pwritev,pwritev2,fsync,fdatasync,sync_file_range,rename,renameat,renameat2,unlink,unlinkat,ftruncate,fallocate,io_uring_enter \
  "$BIN" --config "$D/kds.conf" > "$D/stdout.txt" 2>&1 &
SPID=$!
echo "$SPID" > "$D/strace.pid"
sleep "$SECS"
# SIGTERM to the server only (strace's child), never by name.
SRV=$(pgrep -P "$SPID" | head -1)
echo "server=$SRV" >> "$D/stdout.txt"
[ -n "$SRV" ] && kill -TERM "$SRV"
wait "$SPID"
echo "done $LABEL"
