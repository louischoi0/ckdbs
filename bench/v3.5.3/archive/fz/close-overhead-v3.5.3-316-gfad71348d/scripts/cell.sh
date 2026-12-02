#!/bin/bash
# cell.sh <run-root> <tag> <bin-dir> <cores> <terminals> <warehouses> <durability> <seconds> <ash 0|1>
# FZ close A/B cell: eqbench scenario 5 against a fresh KDS server on CPUs 0..cores-1, harness on 16-23.
# bench/v3.5.3/archive/fz/cell.sh less fzsample.py (it reads FZ's view, which the base lacks) and
# with ash_interval_ms = 100 and window.py only where <ash> is 1 (the last run of a cell).
set -u
root=$1 tag=$2 BIN=$3 cores=$4 term=$5 wh=$6 dur=$7 secs=$8 ash=$9
W=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-fz
FN=$W/bench/v3.5.3/archive/fn; REPO=$W
d=$root/$tag; scpu=0-$((cores - 1)); hcpu=16-23; port=15881
rm -rf "$d"; mkdir -p "$d/data"
{ date -u +%FT%TZ; cat /proc/loadavg; pgrep -a -f "cc1plus|cmake --build|ctest|kds_tests" | cut -c1-120 || echo none; } > "$d/host.txt"
df -T "$d" | tail -1 > "$d/device.txt"
sha256sum "$BIN/kds_server" "$BIN/eqbench" > "$d/binaries.txt"
echo "cores=$cores terminals=$term warehouses=$wh durability=$dur seconds=$secs ash=$ash server_cpus=$scpu harness_cpus=$hcpu" > "$d/shape.txt"
kpid=""; win=""
trap '[ -n "$win" ] && kill "$win" 2>/dev/null; [ -n "$kpid" ] && kill -9 "$kpid" 2>/dev/null' EXIT
sets=(--set terminals=$term --set warehouses=$wh --set seconds=$secs --set alone=50 --set warmup=10)
{ echo "data_file = $d/data/kds.db"; echo "cores = $cores"; echo "port = $port"; echo "durability = $dur"
  echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 262144"
  [ "$ash" = 1 ] && echo "ash_interval_ms = 100"; } > "$d/kds.conf"
taskset -c "$scpu" nohup "$BIN/kds_server" --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
kpid=$!
for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null && break; sleep 0.2; done
kill -0 "$kpid" 2>/dev/null || { echo "server failed" > "$d/FAIL"; exit 1; }
if [ "$ash" = 1 ]; then
  taskset -c $hcpu python3 -I "$FN/window.py" kds "$d/status.cell" "$secs" "$scpu" "$hcpu" "$port" "$d/window.json" "$REPO/tools" 1 0 2> "$d/window.err" &
  win=$!
fi
timeout --foreground 900 taskset -c $hcpu "$BIN/eqbench" --engine kds --kds 127.0.0.1:$port --kds-durability "$dur" \
  --scenario s5 --seed 1 --status "$d/status.cell" --json "$d/out.json" --server-cpu "pid:$kpid" "${sets[@]}" 2> "$d/stderr"
rc=$?
if [ -n "$win" ]; then for _ in $(seq 1 150); do kill -0 "$win" 2>/dev/null || break; sleep 0.1; done; kill "$win" 2>/dev/null; wait "$win" 2>/dev/null; win=""; fi
kill "$kpid" 2>/dev/null; for _ in $(seq 1 100); do kill -0 "$kpid" 2>/dev/null || break; sleep 0.1; done; kill -9 "$kpid" 2>/dev/null; kpid=""
grep -v "TXN_CONFLICT" "$d/data/kds.log" > "$d/serverlog.other" 2>/dev/null
echo "rc $rc" > "$d/rc"
head -c 65536 "$d/stderr" > "$d/stderr.head" 2>/dev/null; rm -rf "$d/data" "$d/stderr"
touch "$d/done"
