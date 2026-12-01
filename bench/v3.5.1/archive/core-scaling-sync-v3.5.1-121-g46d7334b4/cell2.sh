#!/bin/bash
# cell2.sh <tag> <cores> <server-cpus> <terminals> <seconds> <warehouses> <durability>
set -u
tag=$1 cores=$2 scpu=$3 term=$4 secs=$5 wh=$6 dur=$7
cdur=$dur; [ "$dur" = relaxed ] && cdur=default
B=$HOME/bench-runs/core-scaling; d=$B/sync/runs/$tag; port=15801
rm -rf "$d"; mkdir -p "$d/data"
{ date -u +%FT%TZ; cat /proc/loadavg; pgrep -a -f "cc1plus|cmake --build|ctest|kds_tests" || echo "no build or test process"; } > "$d/host.txt"
{ echo "data_file = $d/data/kds.db"; echo "cores = $cores"; echo "port = $port"; echo "durability = $dur"
  echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 262144"; } > "$d/kds.conf"
taskset -c "$scpu" nohup $B/bin/kds_server --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
kpid=$!
for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null && break; sleep 0.2; done
kill -0 $kpid || { echo "server failed" > "$d/FAIL"; exit 1; }
echo "$tag start $(date -u +%T)" >> $B/sync/status
python3 -I $B/sync/sampler.py $port $d/samples.jsonl $d/stop 2> $d/sampler.err &
t0=$(date +%s)
taskset -c 16-23 $B/bin/eqbench --engine kds --kds 127.0.0.1:$port --kds-durability $cdur --scenario s5 --seed 1 \
  --server-cpu pid:$kpid --status $d/status.cell --json $d/out.json.part \
  --set terminals=$term --set warehouses=$wh --set seconds=$secs --set alone=50 --set warmup=10 2> $d/stderr
rc=$?
touch $d/stop
echo "rc $rc $(( $(date +%s)-t0 ))s" > $d/rc
[ -f $d/out.json.part ] && mv $d/out.json.part $d/out.json
{ date -u +%FT%TZ; cat /proc/loadavg; } >> "$d/host.txt"
kill $kpid; for _ in $(seq 1 100); do kill -0 $kpid 2>/dev/null || break; sleep 0.1; done; kill -9 $kpid 2>/dev/null
cp $d/data/kds.log $d/serverlog 2>/dev/null
rm -rf $d/data/kds.db*
echo "$tag end rc=$rc $(date -u +%T)" >> $B/sync/status
touch $d/done
