#!/bin/bash
# The arm starts, builds its pool, takes segment 0's body from it and listens.
set -u
d=$(mktemp -d /home/ukjin/bench-runs/ge/s3-smoke.XXXXXX); mkdir -p "$d/data"
{ echo "data_file = $d/data/kds.db"; echo "cores = 2"; echo "port = 15874"; echo "durability = group"
  echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 16384"; } > "$d/kds.conf"
t0=$(date +%s.%N)
KDS_GE_BODY_POOL=4 KDS_GE_BODY_LOG="$d/bodies" /home/ukjin/bench-runs/ge/bin-s3arm/kds_server --config "$d/kds.conf" > "$d/stdout.log" 2>&1 &
pid=$!
for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/15874) 2>/dev/null && break; kill -0 $pid 2>/dev/null || break; sleep 0.2; done
echo "listening after $(echo "$(date +%s.%N) - $t0" | bc) s; alive: $(kill -0 $pid 2>/dev/null && echo yes || echo no)"
cat "$d/bodies"; ls -la "$d/data" | head -20
kill $pid; for _ in $(seq 1 50); do kill -0 $pid 2>/dev/null || break; sleep 0.1; done; kill -9 $pid 2>/dev/null
head -5 "$d/stdout.log"
find "$d" -type f -delete; find "$d" -depth -type d -empty -delete
