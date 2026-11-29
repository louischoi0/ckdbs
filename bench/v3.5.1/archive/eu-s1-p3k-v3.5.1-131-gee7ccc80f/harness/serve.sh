#!/bin/bash
# serve.sh <dir> <port> <cores> <cpus> [nocache]
set -u
d=$1 port=$2 cores=$3 cpus=$4
rm -rf "$d"; mkdir -p "$d/data"
cat > "$d/kds.conf" <<C
data_file = $d/data/kds.db
cores = $cores
port = $port
durability = group
log_dir = $d/data
log_file = kds.log
log_level = warn
buffer_pool_frames = 262144
C
if [ "${5:-}" = nocache ]; then export KDS_EU_NO_CACHE=1; fi
taskset -c "$cpus" nohup $HOME/bench-runs/eu-s1/build/kds_server --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
echo $! > "$d/pid"
for _ in $(seq 1 100); do (exec 3<>/dev/tcp/127.0.0.1/$port) 2>/dev/null && exit 0; sleep 0.1; done
echo "server on $port did not come up"; exit 1
