#!/bin/bash
# GF-S1: the arm's pool, as GE-S3's (s3_pool.sh): <n> files of a segment's size (64 MiB), each
# written through and fsynced, on the log's filesystem, made once before the builds so that the
# device is idle of it for the builds' length before the first probe.
set -u
n=${1:-40}
p=/home/ukjin/bench-runs/gf/s1pool; mkdir -p "$p"
t0=$(date +%s.%N)
for i in $(seq 0 $((n - 1))); do
  [ -f "$p/ge-pool-$i.body" ] || dd if=/dev/zero of="$p/ge-pool-$i.body" bs=1M count=64 conv=fsync 2> /dev/null
done
echo "$(date -u +%T) pool: $(ls "$p" | wc -l) files, $(du -sm "$p" | cut -f1) MiB, $(echo "$(date +%s.%N) - $t0" | bc) s" | tee -a /home/ukjin/bench-runs/gf/s1/times.log
