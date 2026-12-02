#!/bin/bash
# GF-S1: the spike binary's three switches seen to act at a start, before any cell.
# One core, no load: the pool's take, the paced build's note, and the "-w" start. Each server is
# killed by the pid this script started. The data is on disk and removed.
set -u
bin=/home/ukjin/bench-runs/gf/bin-s
L=/home/ukjin/bench-runs/gf/s1/times.log
t0=$(date +%s)
one() {  # name env...
  name=$1; shift
  d=$(mktemp -d /home/ukjin/bench-runs/gf/s1-smoke.XXXXXX); mkdir -p "$d/data" "$d/pool"
  [ "$name" = pool ] && for i in 0 1; do dd if=/dev/zero of="$d/pool/ge-pool-$i.body" bs=1M count=64 conv=fsync 2> /dev/null; done
  { echo "data_file = $d/data/kds.db"; echo "cores = 1"; echo "port = 15874"; echo "durability = group"
    echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 16384"; } > "$d/kds.conf"
  env KDS_GE_BODY_LOG="$d/bodies" SMOKE_POOL="$d/pool" "$@" bash -c '
    [ -n "${USE_POOL:-}" ] && export KDS_GE_BODY_POOL_DIR=$SMOKE_POOL
    exec "$0" --config "$1"' "$bin/kds_server" "$d/kds.conf" > "$d/stdout.log" 2>&1 &
  pid=$!
  for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/15874) 2>/dev/null && break; kill -0 $pid 2>/dev/null || break; sleep 0.2; done
  sleep 1
  echo "== $name: alive $(kill -0 $pid 2>/dev/null && echo yes || echo no)"
  cat "$d/bodies" 2>/dev/null | sed 's|/home/ukjin/bench-runs/gf/||'
  kill $pid; for _ in $(seq 1 50); do kill -0 $pid 2>/dev/null || break; sleep 0.1; done; kill -9 $pid 2>/dev/null
  tail -2 "$d/stdout.log"
  rm -rf "$d"
}
one base-as-built
one pool USE_POOL=1
one pace-datasync KDS_GF_PACE=datasync
one pace-range KDS_GF_PACE=range
one no-inline KDS_GF_NO_INLINE_SYNC=1
echo "$(date -u +%T) smoke $(( $(date +%s) - t0 ))s" | tee -a "$L"
