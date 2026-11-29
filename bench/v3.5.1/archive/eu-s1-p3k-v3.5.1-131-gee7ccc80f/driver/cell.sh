#!/bin/bash
# cell.sh <tag> <arm old|new|off> <cores> <server-cpus> <scenario> [eqbench args ...]
set -u
tag=$1 arm=$2 cores=$3 scpu=$4 scen=$5; shift 5
B=$HOME/bench-runs/eu-s1; d=$B/runs/$tag; port=15821
CLI=$HOME/workspaces/ckdbs/.claude/worktrees/plan-cache-exploration-workorder/tools/ckdbs_cli.py
rm -rf "$d"; mkdir -p "$d/data"
{ date -u +%FT%TZ; cat /proc/loadavg; pgrep -a -x "cc1plus|cmake|ninja|ctest|kds_tests|cargo" || echo "no build or test process"; } > "$d/host.txt"
{ echo "data_file = $d/data/kds.db"; echo "cores = $cores"; echo "port = $port"; echo "durability = group"
  echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 262144"; } > "$d/kds.conf"
case $arm in old) bin=kds_old; envv="A=1";; new) bin=kds_new; envv="A=1";; off) bin=kds_new; envv="KDS_EU_NO_CACHE=1";; esac
env $envv taskset -c "$scpu" nohup $B/bin/$bin --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
kpid=$!
for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null && break; sleep 0.2; done
kill -0 $kpid || { echo "server failed" > "$d/FAIL"; exit 1; }
echo "$tag start $(date -u +%T)" >> $B/status
t0=$(date +%s)
taskset -c 16-23 $B/bin/eqbench --engine kds --kds 127.0.0.1:$port --kds-durability group --scenario $scen --seed 1 \
  --server-cpu pid:$kpid --status $d/status.cell --json $d/out.json.part "$@" 2> $d/stderr
rc=$?
echo "rc $rc $(( $(date +%s)-t0 ))s" > $d/rc
[ -f $d/out.json.part ] && mv $d/out.json.part $d/out.json
python3 $CLI --port $port "SELECT kind, calls, compile_us, cpu_us, total_us, shape_text FROM sys.statement_stats" > $d/stats.txt 2>&1
{ date -u +%FT%TZ; cat /proc/loadavg; } >> "$d/host.txt"
kill $kpid; for _ in $(seq 1 100); do kill -0 $kpid 2>/dev/null || break; sleep 0.1; done; kill -9 $kpid 2>/dev/null
rm -rf $d/data/kds.db*
echo "$tag end rc=$rc $(date -u +%T)" >> $B/status
