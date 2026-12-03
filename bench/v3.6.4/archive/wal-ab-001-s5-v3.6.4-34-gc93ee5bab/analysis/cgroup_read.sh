#!/bin/bash
# Read-only: memory limits up this session's cgroup tree, and the host's reclaim settings, as they read now (after the pass).
date -u '+%Y-%m-%d %H:%M UTC'
p=$(sed -E 's/^0:://' /proc/self/cgroup)
while [ -n "$p" ] && [ "$p" != "/" ]; do
  d=/sys/fs/cgroup$p
  echo "$p memory.max=$(cat $d/memory.max 2>&1) memory.high=$(cat $d/memory.high 2>&1) memory.low=$(cat $d/memory.low 2>&1) memory.min=$(cat $d/memory.min 2>&1)"
  p=$(dirname "$p")
done
echo "root memory.max: $(cat /sys/fs/cgroup/memory.max 2>&1)"
for f in watermark_boost_factor min_free_kbytes watermark_scale_factor swappiness vfs_cache_pressure dirty_background_ratio dirty_ratio zone_reclaim_mode; do echo "vm.$f=$(cat /proc/sys/vm/$f)"; done
echo "THP enabled: $(cat /sys/kernel/mm/transparent_hugepage/enabled)"
echo "lru_gen: $(cat /sys/kernel/mm/lru_gen/enabled) min_ttl_ms=$(cat /sys/kernel/mm/lru_gen/min_ttl_ms)"
grep -E '^(MemTotal|MemFree|MemAvailable|Cached|SwapTotal)' /proc/meminfo
grep -E '^(pageoutrun|kswapd_low_wmark_hit_quickly|kswapd_high_wmark_hit_quickly|kswapd_inodesteal|compact_stall|compact_success|pgsteal_kswapd|pgscan_kswapd|allocstall_normal|thp_fault_alloc)' /proc/vmstat
