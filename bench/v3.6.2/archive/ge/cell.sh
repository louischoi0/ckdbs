#!/bin/bash
# cell.sh <run-root> <tag> <bin-dir> <cores> <terminals> <warehouses> <durability> <seconds> [mode] [wal-dir] [data-dir]
#
# One cell of GE (instructions/v3.2.0/workorder-ge-commit-wait-two-syncs.md),
# GC's cell (bench/v3.5.3/archive/gc/cell.sh) with three changes: the
# sampler is gesample.py (the histogram's `bytes` with its count); mode
# "wcpu" moves the WAL writer's thread to the CPU after the server's last
# (H6's placement arm); and [wal-dir], when given, is the log's directory
# (`wal_dir`) - the tmpfs floor of GE-Q1, removed when the cell ends, its
# size kept in waldir.txt; and [data-dir], when given, is where the data file
# goes instead of <run-root> - GE-S2's "log alone on the device" arm puts it on
# tmpfs with [wal-dir] on disk, so nothing of the data file reaches the log's
# device; removed when the cell ends, its size kept in datadir.txt. GC's
# header follows.
#
# One cell of GC (instructions/v3.2.0/workorder-gc-commit-wait-outside-the-sync.md):
# eqbench scenario 5 against a fresh KDS server on CPUs 0..cores-1, the harness
# and every helper on CPUs 16-23 (FN-R7's placement). FN's cell
# (../fn/cell.sh) less its PostgreSQL, strace and round-trip arms, with the
# server's binaries named per cell (an A/B runs two directories) and one
# reader more, gcsample.py: 1 Hz `sys.commit_wait_spans`,
# `sys.commit_wait_span_histogram`, the WAL, scheduler and contention fields
# of `sys.meta`, three wait events and every thread's schedstat.
#   mode  "perf": the server sampled by `perf record -F 999 --call-graph fp`
#         for 20 s from 3 s into the mix (the binaries are built with frame
#         pointers); perf.data is not kept, its text is.
# Every cell runs `ash_interval_ms = 100` and keeps its waits in window.json
# (bench/README.md, "The last run of a repeated cell collects its waits": a
# GC cell is run once a binary and is its own last run).
# The data file and the WAL are under <run-root>, a disk path.
set -u
root=$1 tag=$2 BIN=$3 cores=$4 term=$5 wh=$6 dur=$7 secs=$8 mode=${9:-} waldir=${10:-} datadir=${11:-}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../../.." && pwd)
FN=$REPO/bench/v3.5.3/archive/fn
d=$root/$tag; scpu=0-$((cores - 1)); hcpu=16-23
port=15873
rm -rf "$d"; mkdir -p "$d/data"
host() { date -u +%FT%TZ; cat /proc/loadavg; p=$(pgrep -a -f "cc1plus|cmake --build|ctest|kds_tests" | cut -c1-120); echo "${p:-no build or test process}"; }
held() { ss -ltn | awk '{print $4}' | grep -qE "[:.]$1\$"; }
fail() { echo "$1" > "$d/FAIL"; echo "rc fail 0s" > "$d/rc"; touch "$d/done"; exit 1; }
host > "$d/host.txt"
df -T "$d" | tail -1 > "$d/device.txt"
sha256sum "$BIN/kds_server" "$BIN/eqbench" > "$d/binaries.txt"
kpid=""; smp=""; win=""; prf=""
trap '[ -n "$win" ] && kill "$win" 2>/dev/null; [ -n "$prf" ] && kill "$prf" 2>/dev/null; [ -n "$smp" ] && kill "$smp" 2>/dev/null; [ -n "$kpid" ] && kill -9 "$kpid" 2>/dev/null; [ -n "$waldir" ] && rm -rf "$waldir"; [ -n "$datadir" ] && rm -rf "$datadir"' EXIT
t0=$(date +%s)
held $port && fail "port $port is held before the cell"
[ -n "$datadir" ] && { rm -rf "$datadir"; mkdir -p "$datadir"; df -T "$datadir" | tail -1 > "$d/datadevice.txt"; }
{ echo "data_file = ${datadir:-$d/data}/kds.db"; echo "cores = $cores"; echo "port = $port"; echo "durability = $dur"
  echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 262144"
  echo "ash_interval_ms = 100"
  if [ -n "$waldir" ]; then rm -rf "$waldir"; mkdir -p "$waldir"; echo "wal_dir = $waldir"; fi; } > "$d/kds.conf"
[ -n "$waldir" ] && df -T "$waldir" | tail -1 > "$d/waldevice.txt"
taskset -c "$scpu" nohup "$BIN/kds_server" --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
kpid=$!
echo "$kpid" > "$d/server.pid"
# GE_START_WAIT: how many 0.2 s polls the port is waited for (150, 30 s, unless set; GE-S3's first
# pass set 450 for an arm that zeroed 2.5 GiB before it listened). A server that died stops the wait,
# and one that is alive and not listening at its end fails the cell.
for _ in $(seq 1 "${GE_START_WAIT:-150}"); do (exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null && break; kill -0 "$kpid" 2>/dev/null || break; sleep 0.2; done
kill -0 "$kpid" 2>/dev/null || fail "server failed"
(exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null || fail "server not listening after the start wait"
if [ "$mode" = wcpu ]; then
  # H6: the writer's thread alone on the CPU after the server's last.
  for t in /proc/$kpid/task/*; do
    [ "$(cat "$t/comm" 2>/dev/null)" = kds-wal-writer ] && taskset -pc "$cores" "$(basename "$t")" > "$d/wcpu.txt" 2>&1
  done
  [ -s "$d/wcpu.txt" ] || fail "no kds-wal-writer thread to place"
fi
taskset -c $hcpu python3 -I "$HERE/gesample.py" $port "$d/gcsamples.jsonl" "$d/stop" "$kpid" "$REPO/tools" 2> "$d/gcsample.err" &
smp=$!
taskset -c $hcpu python3 -I "$FN/window.py" kds "$d/status.cell" "$secs" "$scpu" "$hcpu" "$port" "$d/window.json" "$REPO/tools" 1 0 2> "$d/window.err" &
win=$!
if [ "$mode" = perf ]; then
  ( for _ in $(seq 1 3000); do grep -q "phase mix" "$d/status.cell" 2>/dev/null && break; sleep 0.1; done
    grep -q "phase mix" "$d/status.cell" 2>/dev/null || exit 0
    sleep 3; exec taskset -c $hcpu perf record -F 999 --call-graph fp -p "$kpid" -o "$d/data/perf.data" -- sleep 20 > "$d/perf.record.txt" 2>&1 ) &
  prf=$!
fi
timeout --foreground 900 taskset -c $hcpu "$BIN/eqbench" --engine kds --kds 127.0.0.1:$port --kds-durability "$dur" \
  --scenario s5 --seed 1 --status "$d/status.cell" --json "$d/out.json.part" --server-cpu "pid:$kpid" \
  --set terminals=$term --set warehouses=$wh --set seconds=$secs --set alone=50 --set warmup=10 2> "$d/stderr"
rc=$?
for _ in $(seq 1 150); do kill -0 "$win" 2>/dev/null || break; sleep 0.1; done; kill "$win" 2>/dev/null; wait "$win" 2>/dev/null; win=""
[ -s "$d/window.err" ] || rm -f "$d/window.err"
[ -n "$prf" ] && { [ "$rc" = 0 ] || kill "$prf" 2>/dev/null; wait "$prf" 2>/dev/null; prf=""; }
touch "$d/stop"; for _ in $(seq 1 30); do kill -0 "$smp" 2>/dev/null || break; sleep 0.1; done
kill "$smp" 2>/dev/null; wait "$smp" 2>/dev/null; smp=""
[ -s "$d/gcsample.err" ] || rm -f "$d/gcsample.err"
alive=yes; kill -0 "$kpid" 2>/dev/null || alive=no
echo "server_alive_at_return=$alive" > "$d/stopcheck"
kill "$kpid" 2>/dev/null; for _ in $(seq 1 100); do kill -0 "$kpid" 2>/dev/null || break; sleep 0.1; done; kill -9 "$kpid" 2>/dev/null; kpid=""
if [ -s "$d/data/perf.data" ]; then
  p="$d/data/perf.data"
  taskset -c $hcpu perf report -i "$p" --stdio --no-children --sort comm,sym -g none --percent-limit 0.3 2> /dev/null | grep -v '^$' > "$d/perf.self.txt"
  # Who calls the yield (H6): the samples whose chain holds a sched_yield
  # frame, by thread name and nearest engine frame (perfyield.py).
  taskset -c $hcpu perf script -i "$p" -F comm,ip,sym 2> /dev/null | taskset -c $hcpu python3 -I "$HERE/perfyield.py" > "$d/perf.yield.txt" 2>&1
fi
grep -v "TXN_CONFLICT" "$d/data/kds.log" > "$d/serverlog.other" 2>/dev/null
echo "rc $rc $(( $(date +%s) - t0 ))s" > "$d/rc"
[ -f "$d/out.json.part" ] && mv "$d/out.json.part" "$d/out.json"
host >> "$d/host.txt"
[ -n "$waldir" ] && { du -sb "$waldir" > "$d/waldir.txt" 2>&1; rm -rf "$waldir"; }
[ -n "$datadir" ] && { du -sb "$datadir" > "$d/datadir.txt" 2>&1; rm -rf "$datadir"; }
head -c 65536 "$d/stderr" > "$d/stderr.head" 2>/dev/null; rm -rf "$d/data" "$d/stderr" "$d/stop"
touch "$d/done"
