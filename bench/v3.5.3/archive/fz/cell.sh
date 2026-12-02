#!/bin/bash
# cell.sh <run-root> <tag> <bin-dir> <engine kds|pg> <cores> <terminals> <warehouses> <durability> <seconds> [placement apart|shared]
#
# One FZ cell (instructions/v3.2.0/workorder-fz-run-queue-wait.md FZ-S2,
# FZ-S3): eqbench scenario 5 against a fresh server on CPUs 0..cores-1 -
# KDS, or PostgreSQL 18 in its container pinned there - the harness and
# every reader on CPUs 16-23 (FN-R7's placement, "apart"), or on the
# server's own CPUs ("shared", FZ-S3's H6 arm). GC's cell (../gc/cell.sh)
# less its perf arm, with FZ's 1 Hz reader (fzsample.py) and FN's window
# reader; PostgreSQL's arm is FN's (../fn/cell.sh). Every KDS cell runs
# `ash_interval_ms = 100` and keeps its waits in window.json (bench/README.md,
# "The last run of a repeated cell collects its waits": an FZ cell is run
# once and is its own last run). The data file and the WAL are under
# <run-root>, a disk path.
set -u
root=$1 tag=$2 BIN=$3 engine=$4 cores=$5 term=$6 wh=$7 dur=$8 secs=$9 place=${10:-apart}
HERE=$(cd "$(dirname "$0")" && pwd)
FN=$HERE/../fn
REPO=$(cd "$HERE/../../../.." && pwd)
d=$root/$tag; scpu=0-$((cores - 1)); hcpu=16-23
[ "$place" = shared ] && hcpu=$scpu
port=15881; pgport=15882
rm -rf "$d"; mkdir -p "$d/data"
host() { date -u +%FT%TZ; cat /proc/loadavg; pgrep -a -f "cc1plus|cmake --build|ctest|kds_tests" | cut -c1-120 || echo "no build or test process"; }
fail() { echo "$1" > "$d/FAIL"; echo "rc fail 0s" > "$d/rc"; touch "$d/done"; exit 1; }
host > "$d/host.txt"
df -T "$d" | tail -1 > "$d/device.txt"
sha256sum "$BIN/kds_server" "$BIN/eqbench" > "$d/binaries.txt"
echo "engine=$engine cores=$cores terminals=$term warehouses=$wh durability=$dur seconds=$secs placement=$place server_cpus=$scpu harness_cpus=$hcpu" > "$d/shape.txt"
kpid=""; smp=""; win=""
trap '[ -n "$win" ] && kill "$win" 2>/dev/null; [ -n "$smp" ] && kill "$smp" 2>/dev/null; [ -n "$kpid" ] && kill -9 "$kpid" 2>/dev/null' EXIT
t0=$(date +%s)
sets=(--set terminals=$term --set warehouses=$wh --set seconds=$secs --set alone=50 --set warmup=10)
if [ "$engine" = kds ]; then
  { echo "data_file = $d/data/kds.db"; echo "cores = $cores"; echo "port = $port"; echo "durability = $dur"
    echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 262144"
    echo "ash_interval_ms = 100"; } > "$d/kds.conf"
  taskset -c "$scpu" nohup "$BIN/kds_server" --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
  kpid=$!
  for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null && break; sleep 0.2; done
  kill -0 "$kpid" 2>/dev/null || fail "server failed"
  taskset -c $hcpu python3 -I "$HERE/fzsample.py" kds $port "$d/samples.jsonl" "$d/stop" "$kpid" "$REPO/tools" 2> "$d/sample.err" &
  smp=$!
  taskset -c $hcpu python3 -I "$FN/window.py" kds "$d/status.cell" "$secs" "$scpu" "$hcpu" "$port" "$d/window.json" "$REPO/tools" 1 0 2> "$d/window.err" &
  win=$!
  timeout --foreground 900 taskset -c $hcpu "$BIN/eqbench" --engine kds --kds 127.0.0.1:$port --kds-durability "$dur" \
    --scenario s5 --seed 1 --status "$d/status.cell" --json "$d/out.json.part" --server-cpu "pid:$kpid" "${sets[@]}" 2> "$d/stderr"
  rc=$?
else
  "$REPO/tools/eqbench/servers.sh" pg-down
  "$REPO/tools/eqbench/servers.sh" pg-up $pgport > "$d/pg-version.txt" 2> "$d/pg-up.err" || { "$REPO/tools/eqbench/servers.sh" pg-down; fail "pg-up failed"; }
  "$REPO/tools/eqbench/servers.sh" pin eq-pg "$scpu"
  cg=$("$REPO/tools/eqbench/servers.sh" cgroup eq-pg)
  # The backends fork at each terminal's connect: pinned again once the load has them.
  ( for _ in $(seq 1 3000); do grep -q "phase" "$d/status.cell" 2>/dev/null && break; sleep 0.1; done
    sleep 2; "$REPO/tools/eqbench/servers.sh" pin eq-pg "$scpu" ) &
  taskset -c $hcpu python3 -I "$HERE/fzsample.py" pg "$cg" "$d/samples.jsonl" "$d/stop" - "$REPO/tools" 2> "$d/sample.err" &
  smp=$!
  taskset -c $hcpu python3 -I "$FN/window.py" pg "$d/status.cell" "$secs" "$scpu" "$hcpu" "$pgport" "$d/window.json" "$REPO/tools" 1 0 2> "$d/window.err" &
  win=$!
  timeout --foreground 900 taskset -c $hcpu "$BIN/eqbench" --engine pg --pg "host=127.0.0.1 port=$pgport user=postgres dbname=bench" \
    --scenario s5 --seed 1 --status "$d/status.cell" --json "$d/out.json.part" --server-cpu "cgroup:$cg" "${sets[@]}" 2> "$d/stderr"
  rc=$?
fi
for _ in $(seq 1 150); do kill -0 "$win" 2>/dev/null || break; sleep 0.1; done; kill "$win" 2>/dev/null; wait "$win" 2>/dev/null; win=""
touch "$d/stop"; for _ in $(seq 1 30); do kill -0 "$smp" 2>/dev/null || break; sleep 0.1; done
kill "$smp" 2>/dev/null; wait "$smp" 2>/dev/null; smp=""
for f in window.err sample.err; do [ -s "$d/$f" ] || rm -f "$d/$f"; done
if [ "$engine" = kds ]; then
  alive=yes; kill -0 "$kpid" 2>/dev/null || alive=no
  echo "server_alive_at_return=$alive" > "$d/stopcheck"
  kill "$kpid" 2>/dev/null; for _ in $(seq 1 100); do kill -0 "$kpid" 2>/dev/null || break; sleep 0.1; done; kill -9 "$kpid" 2>/dev/null; kpid=""
  grep -v "TXN_CONFLICT" "$d/data/kds.log" > "$d/serverlog.other" 2>/dev/null
else
  "$REPO/tools/eqbench/servers.sh" pg-down
fi
echo "rc $rc $(( $(date +%s) - t0 ))s" > "$d/rc"
[ -f "$d/out.json.part" ] && mv "$d/out.json.part" "$d/out.json"
host >> "$d/host.txt"
gzip -f "$d/samples.jsonl" 2>/dev/null
head -c 65536 "$d/stderr" > "$d/stderr.head" 2>/dev/null; rm -rf "$d/data" "$d/stderr" "$d/stop"
touch "$d/done"
