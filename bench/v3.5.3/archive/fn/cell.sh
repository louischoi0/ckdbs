#!/bin/bash
# cell.sh <run-root> <tag> <engine> <cores> <terminals> <warehouses> <durability> <seconds> [mode]
#
# One cell of FN (instructions/v3.2.0/workorder-fn-scenario-5-above-one-core.md):
# eqbench scenario 5 against a fresh server on CPUs 0..cores-1, the harness and
# every helper of this script on CPUs 16-23 (FN-R1).
#   engine  kds | pg
#   mode    (kds) "strace": the server under `strace -c -f`; "idle": no client
#           and no sampler, the server left alone for <seconds> under
#           `strace -c -f`; "perf": the server sampled by `perf record -F 999
#           -g` for 25 s from 3 s into the mix; "idleperf": no client, the
#           idle server sampled for <seconds> with `--call-graph dwarf`.
#           perf.data is not kept: its text is (perf.dso.txt by object,
#           perf.self.txt by symbol, perf.children.txt by symbol with what it
#           called, which is where a system call's whole kernel time reads)
#           (pg)  "profile": pg_stat_statements and track_io_timing, which is
#           what turns eqbench's 1 ms wait sampler on (EO's profile pass)
# PostgreSQL ignores <durability>: it runs at its defaults
# (synchronous_commit = on).
# Every cell with a client writes window.json (window.py): the governor, the
# server CPUs' frequency at the mix's start and end and the harness's CPU share
# (FN-R7). Two settings from the environment:
#   FN_ASH=1     the cell collects its waits (bench/README.md, "The last run
#                of a repeated cell collects its waits"): KDS runs
#                ash_interval_ms = 100 and window.json carries sys.ash and
#                the wait views' deltas; PostgreSQL's carries pg_stat_activity
#                at 10 Hz
#   FN_RTT_US=n  the round-trip arm (FN-R8): the round trip at the setting is
#                measured over the cell's port before the cell (rtt.txt), the
#                load runs unarmed, window.py arms it at the first timed
#                phase and it is cleared after the cell. The cell must then
#                run inside a private network namespace (tools/rtt_arm.sh),
#                or as root with nothing else on the host's loopback
# Binaries are copies under $FN_BIN (bench/README.md rule 3); the data file is
# under <run-root>, a disk path (rule 2).
set -u
root=$1 tag=$2 engine=$3 cores=$4 term=$5 wh=$6 dur=$7 secs=$8 mode=${9:-}
BIN=${FN_BIN:-$HOME/bench-runs/fn/bin}
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../../../.." && pwd)
d=$root/$tag; scpu=0-$((cores - 1)); hcpu=16-23
kport=15811; pgport=15812
ash=${FN_ASH:-0}; rtt=${FN_RTT_US:-}
port=$kport; [ "$engine" = pg ] && port=$pgport
rm -rf "$d"; mkdir -p "$d/data"
host() { date -u +%FT%TZ; cat /proc/loadavg; pgrep -a -f "cc1plus|cmake --build|ctest|kds_tests" | cut -c1-120 || echo "no build or test process"; }
held() { ss -ltn | awk '{print $4}' | grep -qE "[:.]$1\$"; }
fail() { echo "$1" > "$d/FAIL"; echo "rc fail 0s" > "$d/rc"; touch "$d/done"; exit 1; }
host > "$d/host.txt"
sets=(--set terminals=$term --set warehouses=$wh --set seconds=$secs --set alone=50 --set warmup=10)
common=(--scenario s5 --seed 1 --status "$d/status.cell" --json "$d/out.json.part")
kpid=""; spid=""; smp=""; snap=""; win=""; prf=""
perf_text() {
  local p="$d/data/perf.data" k; [ -s "$p" ] || return
  for k in "dso --no-children --sort dso" "self --no-children --sort sym" "children --children --sort sym"; do
    set -- $k
    taskset -c $hcpu perf report -i "$p" --stdio -g none --percent-limit 0.4 "${@:2}" 2> /dev/null | grep -v '^$' > "$d/perf.$1.txt"
  done
}
t0=$(date +%s)
# window.py beside the client; ended with the cell where the mix never began.
window() { taskset -c $hcpu python3 -I "$HERE/window.py" "$engine" "$d/status.cell" "$secs" "$scpu" "$hcpu" "$port" "$d/window.json" "$REPO/tools" "$ash" "${rtt:-0}" 2> "$d/window.err" & win=$!; }
window_end() { for _ in $(seq 1 150); do kill -0 "$win" 2>/dev/null || break; sleep 0.1; done; kill "$win" 2>/dev/null; wait "$win" 2>/dev/null; win=""; [ -s "$d/window.err" ] || rm -f "$d/window.err"; }
# A cell killed or failed mid-way leaves no window.py polling and no delay armed.
trap '[ -n "$win" ] && kill "$win" 2>/dev/null; [ -n "$prf" ] && kill "$prf" 2>/dev/null; [ -n "$rtt" ] && "$REPO/tools/rtt_arm.sh" off $port nomeasure > /dev/null 2>&1' EXIT
if [ -n "$rtt" ]; then
  # A container a failed cell left would hold the port: pg-up's own check comes too late here.
  [ "$engine" = pg ] && "$REPO/tools/eqbench/servers.sh" pg-down
  held $port && fail "port $port is held before the round trip is measured"
  taskset -c $hcpu "$REPO/tools/rtt_arm.sh" "$rtt" $port > "$d/rtt.txt" 2>&1 || fail "the round trip could not be set"
  "$REPO/tools/rtt_arm.sh" off $port nomeasure > /dev/null || fail "the round trip could not be cleared for the load"
fi
if [ "$engine" = kds ]; then
  # A server an earlier cell left behind would answer the readiness probe.
  held $kport && fail "port $kport is held before the cell"
  { echo "data_file = $d/data/kds.db"; echo "cores = $cores"; echo "port = $kport"; echo "durability = $dur"
    echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 262144"
    [ "$ash" = 1 ] && echo "ash_interval_ms = 100"; } > "$d/kds.conf"
  if [ "$mode" = strace ] || [ "$mode" = idle ]; then
    taskset -c "$scpu" nohup strace -c -f -o "$d/strace.txt" "$BIN/kds_server" --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
    spid=$!
    for _ in $(seq 1 50); do kpid=$(pgrep -P "$spid" | head -n 1); [ -n "$kpid" ] && break; sleep 0.1; done
    [ -n "$kpid" ] || { kill "$spid" 2>/dev/null; fail "no server under strace"; }
  else
    taskset -c "$scpu" nohup "$BIN/kds_server" --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
    kpid=$!
  fi
  for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/$kport) 2>/dev/null && break; sleep 0.2; done
  kill -0 "$kpid" 2>/dev/null || { [ -n "$spid" ] && kill "$spid" 2>/dev/null; fail "server failed"; }
  if [ "$mode" = idle ] || [ "$mode" = idleperf ]; then
    taskset -c $hcpu python3 -I "$HERE/threads.py" "$kpid" > "$d/threads.a.json"
    if [ "$mode" = idleperf ]; then
      taskset -c $hcpu perf record -F 999 --call-graph dwarf -p "$kpid" -o "$d/data/perf.data" -- sleep "$secs" > "$d/perf.record.txt" 2>&1
    else
      sleep "$secs"
    fi
    taskset -c $hcpu python3 -I "$HERE/threads.py" "$kpid" > "$d/threads.b.json"
    rc=0
  else
    FN_TOOLS="$REPO/tools" taskset -c $hcpu python3 -I "$HERE/sampler.py" $kport "$d/samples.jsonl" "$d/stop" 2> "$d/sampler.err" &
    smp=$!
    # Per-thread CPU over 30 s of the mix: a snapshot 3 s after the phase
    # begins and one 30 s later (a mix shorter than 33 s gets none).
    ( for _ in $(seq 1 3000); do grep -q "phase mix" "$d/status.cell" 2>/dev/null && break; sleep 0.1; done
      sleep 3; taskset -c $hcpu python3 -I "$HERE/threads.py" "$kpid" > "$d/threads.a.json.part" && mv "$d/threads.a.json.part" "$d/threads.a.json"
      sleep 30; taskset -c $hcpu python3 -I "$HERE/threads.py" "$kpid" > "$d/threads.b.json.part" && mv "$d/threads.b.json.part" "$d/threads.b.json" ) &
    snap=$!
    window
    if [ "$mode" = perf ]; then
      ( for _ in $(seq 1 3000); do grep -q "phase mix" "$d/status.cell" 2>/dev/null && break; sleep 0.1; done
        grep -q "phase mix" "$d/status.cell" 2>/dev/null || exit 0  # no mix, no sample
        sleep 3; exec taskset -c $hcpu perf record -F 999 -g -p "$kpid" -o "$d/data/perf.data" -- sleep 25 > "$d/perf.record.txt" 2>&1 ) &
      prf=$!
    fi
    timeout --foreground 900 taskset -c $hcpu "$BIN/eqbench" --engine kds --kds 127.0.0.1:$kport --kds-durability "$dur" \
      "${common[@]}" --server-cpu "pid:$kpid" "${sets[@]}" 2> "$d/stderr"
    rc=$?
    window_end
    [ -n "$prf" ] && { [ "$rc" = 0 ] || kill "$prf" 2>/dev/null; wait "$prf" 2>/dev/null; prf=""; }
    kill "$snap" 2>/dev/null; wait "$snap" 2>/dev/null
    # The sampler is stopped and waited for before the next cell can reuse the port.
    touch "$d/stop"; for _ in $(seq 1 30); do kill -0 "$smp" 2>/dev/null || break; sleep 0.1; done
    kill "$smp" 2>/dev/null; wait "$smp" 2>/dev/null
  fi
  # Did the server outlive the client, and did it log a stop of its own (FN-S0)?
  alive=yes; kill -0 "$kpid" 2>/dev/null || alive=no
  echo "server_alive_at_return=$alive stop_lines_before_kill=$(grep -c -E 'stopping|STOP from' "$d/data/kds.log" 2>/dev/null)" > "$d/stopcheck"
  kill "$kpid" 2>/dev/null; for _ in $(seq 1 100); do kill -0 "$kpid" 2>/dev/null || break; sleep 0.1; done; kill -9 "$kpid" 2>/dev/null
  [ -n "$spid" ] && wait "$spid" 2>/dev/null
  perf_text
  grep -v "TXN_CONFLICT" "$d/data/kds.log" > "$d/serverlog.other" 2>/dev/null
  grep -c "TXN_CONFLICT" "$d/data/kds.log" > "$d/serverlog.conflicts" 2>/dev/null
else
  pgmode=(); [ "$mode" = profile ] && pgmode=(profile)
  # A container a failed or killed cell left would hold the port: pg-up checks
  # the port before it removes the old container.
  "$REPO/tools/eqbench/servers.sh" pg-down
  "$REPO/tools/eqbench/servers.sh" pg-up $pgport "${pgmode[@]}" > "$d/pg-version.txt" 2> "$d/pg-up.err" || { "$REPO/tools/eqbench/servers.sh" pg-down; fail "pg-up failed"; }
  "$REPO/tools/eqbench/servers.sh" pin eq-pg "$scpu"
  cg=$("$REPO/tools/eqbench/servers.sh" cgroup eq-pg)
  podman exec eq-pg psql -h 127.0.0.1 -p $pgport -U postgres -d bench -Atc \
    "select name || ' = ' || setting from pg_settings where name in ('synchronous_commit','shared_buffers','fsync','wal_sync_method','max_connections','shared_preload_libraries')" > "$d/pg-settings.txt" 2>&1
  taskset -cp "$(podman inspect -f '{{.State.Pid}}' eq-pg)" > "$d/pg-affinity.txt" 2>&1
  window
  timeout --foreground 900 taskset -c $hcpu "$BIN/eqbench" --engine pg --pg "host=127.0.0.1 port=$pgport user=postgres dbname=bench" \
    "${common[@]}" --server-cpu "cgroup:$cg" "${sets[@]}" 2> "$d/stderr"
  rc=$?
  window_end
  "$REPO/tools/eqbench/servers.sh" pg-down
fi
[ -n "$rtt" ] && { "$REPO/tools/rtt_arm.sh" off $port nomeasure > /dev/null || echo "rtt_cleared_after_cell=no" >> "$d/rtt.txt"; }
# A cell whose round trip was asked for and not armed is no cell at that setting.
if [ "${rtt:-0}" -gt 0 ] && ! grep -q '"rtt_armed": {[^}]*"rc": 0' "$d/window.json" 2>/dev/null; then
  echo "the round trip was not armed" > "$d/FAIL"
fi
echo "rc $rc $(( $(date +%s) - t0 ))s" > "$d/rc"
[ -f "$d/out.json.part" ] && mv "$d/out.json.part" "$d/out.json"
host >> "$d/host.txt"
# Kept: the JSON, the samples and the logs. Not kept: the data file, the WAL
# and a failed client's stderr past its head.
head -c 65536 "$d/stderr" > "$d/stderr.head" 2>/dev/null; rm -rf "$d/data" "$d/stderr" "$d/stop" "$d"/threads.*.part
touch "$d/done"
