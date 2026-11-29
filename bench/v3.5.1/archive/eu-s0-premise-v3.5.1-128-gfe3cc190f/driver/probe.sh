#!/bin/bash
# probe.sh: s1 (bars=10080) on the spike server at cores=1, then 2000 point reads and 2000 three-relation
# join-by-key reads (unnamed statements, one connection each) bracketed by sys.meta reads.
set -u
B=$HOME/bench-runs/eu-s0; d=$B/runs/probe_s1_c1; port=15811
CLI=$HOME/workspaces/ckdbs/.claude/worktrees/plan-cache-exploration-workorder/tools/ckdbs_cli.py
rm -rf "$d"; mkdir -p "$d/data"
{ date -u +%FT%TZ; cat /proc/loadavg; } > "$d/host.txt"
{ echo "data_file = $d/data/kds.db"; echo "cores = 1"; echo "port = $port"; echo "durability = group"
  echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 262144"; } > "$d/kds.conf"
taskset -c 0-1 nohup $B/bin/kds_server_spike --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
kpid=$!
for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null && break; sleep 0.2; done
taskset -c 16-23 $B/bin/eqbench --engine kds --kds 127.0.0.1:$port --kds-durability group --scenario s1 --seed 1 \
  --json $d/out.json --set bars=10080 2> $d/stderr
python3 $CLI --port $port "SELECT * FROM sys.meta" > $d/meta0.txt 2>&1
taskset -c 16-23 python3 $CLI --port $port -f $B/probe_point.sql > $d/point.out 2>&1
python3 $CLI --port $port "SELECT * FROM sys.meta" > $d/meta1.txt 2>&1
taskset -c 16-23 python3 $CLI --port $port -f $B/probe_join.sql > $d/join.out 2>&1
python3 $CLI --port $port "SELECT * FROM sys.meta" > $d/meta2.txt 2>&1
python3 $CLI --port $port "SELECT kind, calls, compile_us, cpu_us, total_us, shape_text FROM sys.statement_stats" > $d/stats.txt 2>&1
kill $kpid; for _ in $(seq 1 100); do kill -0 $kpid 2>/dev/null || break; sleep 0.1; done; kill -9 $kpid 2>/dev/null
rm -rf $d/data/kds.db*
