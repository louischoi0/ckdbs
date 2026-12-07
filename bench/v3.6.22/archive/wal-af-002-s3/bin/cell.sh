#!/bin/bash
# cell.sh <run-root> <tag> <bin-dir> <secs> [conf-extra-file]
#
# One cell of WAL-AF-002-S3 (WAL-AF-001's S4 cell, log_level info) (instructions/v3.6.0/workorder-wal-af-001-data-file-sync-beside-the-log.md,
# Q8): GE's cell (bench/v3.6.2/archive/ge/cell.sh) at 8 cores, 32 terminals, 8 warehouses, group
# durability, with `checkpoint_interval_ms = 5000` and the lines of [conf-extra-file] added to the
# server's configuration, and afsample.py in place of gesample.py (it reads `sys.checkpoints` and
# the checkpoint's contention fields too). The server on CPUs 0-7, the harness and every helper on
# 16-23. The data file and the WAL are under <run-root>, a disk path; removed when the cell ends.
# The server is killed by its own pid.
set -u
root=$1 tag=$2 BIN=$3 secs=$4 extra=${5:-}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-wal-af-002
FN=$REPO/bench/v3.5.3/archive/fn
GE=$REPO/bench/v3.6.2/archive/ge
cores=8 term=32 wh=8 dur=group
d=$root/$tag; scpu=0-7; hcpu=16-23
port=15873
rm -rf "$d"; mkdir -p "$d/data"
host() { date -u +%FT%TZ; cat /proc/loadavg; p=$(pgrep -a -f "cc1plus|cmake --build|ctest|kds_tests" | cut -c1-120); echo "${p:-no build or test process}"; }
held() { ss -ltn | awk '{print $4}' | grep -qE "[:.]$1\$"; }
fail() { echo "$1" > "$d/FAIL"; echo "rc fail 0s" > "$d/rc"; touch "$d/done"; exit 1; }
host > "$d/host.txt"
df -T "$d" | tail -1 > "$d/device.txt"
sha256sum "$BIN/kds_server" "$BIN/eqbench" > "$d/binaries.txt"
kpid=""; smp=""; win=""; dev=""
trap '[ -n "$win" ] && kill "$win" 2>/dev/null; [ -n "$dev" ] && kill "$dev" 2>/dev/null; [ -n "$smp" ] && kill "$smp" 2>/dev/null; [ -n "$kpid" ] && kill -9 "$kpid" 2>/dev/null' EXIT
t0=$(date +%s)
held $port && fail "port $port is held before the cell"
{ echo "data_file = $d/data/kds.db"; echo "cores = $cores"; echo "port = $port"; echo "durability = $dur"
  echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = info"; echo "buffer_pool_frames = 262144"
  echo "ash_interval_ms = 100"; echo "checkpoint_interval_ms = 5000"
  [ -n "$extra" ] && cat "$extra"; } > "$d/kds.conf"
taskset -c "$scpu" nohup "$BIN/kds_server" --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
kpid=$!
echo "$kpid" > "$d/server.pid"
for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null && break; kill -0 "$kpid" 2>/dev/null || break; sleep 0.2; done
kill -0 "$kpid" 2>/dev/null || { cp "$d/data/stdout.log" "$d/stdout.log" 2>/dev/null; fail "server failed"; }
(exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null || fail "server not listening after the start wait"
taskset -c $hcpu python3 -I "$HERE/afsample.py" $port "$d/samples.jsonl" "$d/stop" "$REPO/tools" 2> "$d/sample.err" &
smp=$!
taskset -c $hcpu python3 -I "$GE/devsample.py" "$d/dev.jsonl" "$d/stop" nvme0n1 &
dev=$!
taskset -c $hcpu python3 -I "$FN/window.py" kds "$d/status.cell" "$secs" "$scpu" "$hcpu" "$port" "$d/window.json" "$REPO/tools" 1 0 2> "$d/window.err" &
win=$!
timeout --foreground 900 taskset -c $hcpu "$BIN/eqbench" --engine kds --kds 127.0.0.1:$port --kds-durability "$dur" \
  --scenario s5 --seed 1 --status "$d/status.cell" --json "$d/out.json.part" --server-cpu "pid:$kpid" \
  --set terminals=$term --set warehouses=$wh --set seconds=$secs --set alone=50 --set warmup=10 2> "$d/stderr"
rc=$?
for _ in $(seq 1 150); do kill -0 "$win" 2>/dev/null || break; sleep 0.1; done; kill "$win" 2>/dev/null; wait "$win" 2>/dev/null; win=""
[ -s "$d/window.err" ] || rm -f "$d/window.err"
touch "$d/stop"; for _ in $(seq 1 30); do kill -0 "$smp" 2>/dev/null || break; sleep 0.1; done
kill "$smp" 2>/dev/null; wait "$smp" 2>/dev/null; smp=""
kill "$dev" 2>/dev/null; wait "$dev" 2>/dev/null; dev=""
[ -s "$d/sample.err" ] || rm -f "$d/sample.err"
alive=yes; kill -0 "$kpid" 2>/dev/null || alive=no
echo "server_alive_at_return=$alive" > "$d/stopcheck"
kill "$kpid" 2>/dev/null; for _ in $(seq 1 100); do kill -0 "$kpid" 2>/dev/null || break; sleep 0.1; done; kill -9 "$kpid" 2>/dev/null; kpid=""
grep "checkpoint" "$d/data/kds.log" | tail -400 > "$d/serverlog.checkpoint" 2>/dev/null
grep -v "TXN_CONFLICT" "$d/data/kds.log" | grep -v " checkpoint " | head -200 > "$d/serverlog.other" 2>/dev/null
echo "rc $rc $(( $(date +%s) - t0 ))s" > "$d/rc"
[ -f "$d/out.json.part" ] && mv "$d/out.json.part" "$d/out.json"
host >> "$d/host.txt"
du -sb "$d/data" > "$d/datadir.txt" 2>&1
head -c 65536 "$d/stderr" > "$d/stderr.head" 2>/dev/null; rm -rf "$d/data" "$d/stderr" "$d/stop"
touch "$d/done"
