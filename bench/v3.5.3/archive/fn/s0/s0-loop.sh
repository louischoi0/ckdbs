#!/bin/bash
# s0-loop.sh <iterations> <deadline-epoch>
# FN-S0: the A8 cell of the core-scaling baseline (8 cores on CPUs 0-7, 16
# terminals, 8 warehouses, group, log_level = warn, 40 s mix) in a loop. Per
# iteration one line in results.txt: whether the server was still alive when
# eqbench returned, eqbench's rc, and every "stopping"/"STOP" line the server
# logged before the cell's own kill. Resumes after the last line written.
set -u
N=$1; deadline=$2
B=$HOME/bench-runs/fn; S=$B/s0; port=15811
mkdir -p $S
[ -e $S/s0.done ] && exit 0
i=$(( $(wc -l < $S/results.txt 2>/dev/null || echo 0) + 1 ))
while [ "$i" -le "$N" ] && [ "$(date +%s)" -lt "$deadline" ]; do
  d=$S/run$i; rm -rf "$d"; mkdir -p "$d/data"
  { date -u +%FT%TZ; cat /proc/loadavg; } > "$d/host.txt"
  { echo "data_file = $d/data/kds.db"; echo "cores = 8"; echo "port = $port"; echo "durability = group"
    echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 262144"; } > "$d/kds.conf"
  taskset -c 0-7 nohup $B/bin/kds_server --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
  kpid=$!
  for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null && break; sleep 0.2; done
  date -u +%FT%TZ > $S/heartbeat
  t0=$(date +%s)
  timeout 240 taskset -c 16-23 $B/bin/eqbench --engine kds --kds 127.0.0.1:$port --kds-durability group --scenario s5 --seed 1 \
    --server-cpu pid:$kpid --status $d/status.cell --json $d/out.json \
    --set terminals=16 --set warehouses=8 --set seconds=40 --set alone=50 --set warmup=10 2> $d/stderr
  rc=$?
  secs=$(( $(date +%s) - t0 ))
  # Before the cell's own kill: is the server still there, and did it log a stop?
  alive=yes; kill -0 $kpid 2>/dev/null || alive=no
  stops=$(grep -c -E "stopping|STOP from" "$d/data/kds.log" 2>/dev/null); stops=${stops:-0}
  grep -E "stopping|STOP from" "$d/data/kds.log" > "$d/stoplines.before-kill" 2>/dev/null
  tps=$(python3 -c "import json,sys; j=json.load(open('$d/out.json')); print(j.get('throughput', j.get('tps','?')))" 2>/dev/null || echo "-")
  kill $kpid 2>/dev/null; for _ in $(seq 1 100); do kill -0 $kpid 2>/dev/null || break; sleep 0.1; done; kill -9 $kpid 2>/dev/null
  grep -E "stopping|STOP from" "$d/data/kds.log" > "$d/stoplines.after-kill" 2>/dev/null
  echo "$i $(date -u +%T) rc=$rc secs=$secs server_alive_at_return=$alive stop_lines_before_kill=$stops tps=$tps" >> $S/results.txt
  if [ "$rc" -eq 0 ] && [ "$alive" = yes ] && [ "$stops" -eq 0 ]; then
    # A clean iteration keeps its stop line and its JSON, not its data or stderr.
    rm -rf "$d/data" "$d/stderr"
  else
    cp "$d/data/kds.log" "$d/serverlog" 2>/dev/null; cp "$d/data/stdout.log" "$d/stdout.log" 2>/dev/null
    head -c 65536 "$d/stderr" > "$d/stderr.head"; rm -rf "$d/data/kds.db"* "$d/stderr" "$d/data"/wal* 2>/dev/null
  fi
  date -u +%FT%TZ > $S/heartbeat
  i=$((i + 1))
done
echo "ended $(date -u +%FT%TZ) after $(wc -l < $S/results.txt) iterations" > $S/s0.done
