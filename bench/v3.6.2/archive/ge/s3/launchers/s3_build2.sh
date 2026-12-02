#!/bin/bash
# GE-S3: the arm's second binary, GC's recipe, incrementally in GE-S1's build
# tree (one source file differs from 3ddad5856), into bin-s3arm2; and the
# smoke: a pool of two bodies made by dd, the server started on it, the note read.
set -u
src=/home/ukjin/workspaces/ckdbs/.claude/worktrees/wf-ge
[ "$(git -C "$src" branch --show-current)" = ge-s3-arm-no-body-in-window ] || { echo "not on the arm's branch"; exit 1; }
git -C "$src" diff --quiet HEAD || { echo "tree is dirty"; exit 1; }
bin=/home/ukjin/bench-runs/ge/bin-s3arm2
mkdir -p "$bin"; cp /home/ukjin/bench-runs/ge/bin-s1/eqbench "$bin/eqbench"
t0=$(date +%s)
bash "$src/bench/v3.5.3/archive/gc/build.sh" "$src" /home/ukjin/bench-runs/ge/build-release "$bin"
echo "release build rc=$? seconds=$(( $(date +%s) - t0 ))"
d=$(mktemp -d /home/ukjin/bench-runs/ge/s3-smoke.XXXXXX); mkdir -p "$d/data" "$d/pool"
for i in 0 1; do dd if=/dev/zero of="$d/pool/ge-pool-$i.body" bs=1M count=64 conv=fsync 2> /dev/null; done
{ echo "data_file = $d/data/kds.db"; echo "cores = 2"; echo "port = 15874"; echo "durability = group"
  echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 16384"; } > "$d/kds.conf"
KDS_GE_BODY_POOL_DIR="$d/pool" KDS_GE_BODY_LOG="$d/bodies" "$bin/kds_server" --config "$d/kds.conf" > "$d/stdout.log" 2>&1 &
pid=$!
for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/15874) 2>/dev/null && break; kill -0 $pid 2>/dev/null || break; sleep 0.2; done
echo "alive: $(kill -0 $pid 2>/dev/null && echo yes || echo no)"
cat "$d/bodies"; stat -c '%h links %s bytes %n' "$d/pool"/* "$d/data/kds.db.wal"/*
kill $pid; for _ in $(seq 1 50); do kill -0 $pid 2>/dev/null || break; sleep 0.1; done; kill -9 $pid 2>/dev/null
tail -2 "$d/stdout.log"
find "$d" -type f -delete; find "$d" -depth -type d -empty -delete
