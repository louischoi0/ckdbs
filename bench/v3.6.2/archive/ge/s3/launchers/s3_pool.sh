#!/bin/bash
# GE-S3: the arm's pool, made once outside any cell: <n> files (40 for the
# second pass, 24 for the one-core pair added after the review) of a
# segment's size (64 MiB), each written through and fsynced, on the log's
# filesystem.
set -u
n=${1:-40}
p=/home/ukjin/bench-runs/ge/s3pool; mkdir -p "$p"
t0=$(date +%s.%N)
for i in $(seq 0 $((n - 1))); do
  [ -f "$p/ge-pool-$i.body" ] || dd if=/dev/zero of="$p/ge-pool-$i.body" bs=1M count=64 conv=fsync 2> /dev/null
done
echo "$(date -u +%T) pool: $(ls "$p" | wc -l) files, $(du -sm "$p" | cut -f1) MiB, $(echo "$(date +%s.%N) - $t0" | bc) s"
