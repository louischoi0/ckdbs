#!/bin/bash
# cacheprobe.sh: does a 64 MiB file written and synced on this file system keep its pages,
# idle, and does WILLNEED or a read bring them back? No server runs. Scratch of S5.
D=/home/ukjin/bench-runs/wal-ab-001/s5/cacheprobe
mkdir -p "$D"; f=$D/t.bin
fc() { echo "$(date -u +%T) $1: $(fincore --bytes --noheadings --raw -o RES "$f")"; }
vm() { grep -E '^(pgscan_kswapd|pgscan_direct|pgsteal_kswapd|pgscan_khugepaged|pgscan_proactive|pgsteal_proactive|workingset_refault_file|pgdeactivate) ' /proc/vmstat | tr '\n' ' '; echo; }
cat /proc/sys/vm/min_free_kbytes /proc/sys/vm/watermark_scale_factor /proc/sys/vm/swappiness
cat /sys/kernel/mm/lru_gen/enabled /sys/kernel/mm/lru_gen/min_ttl_ms 2>/dev/null
cat /sys/module/damon_reclaim/parameters/enabled 2>/dev/null
grep -E 'min |low |high |nr_free_pages' /proc/zoneinfo | tr '\n' ' '; echo
vm
dd if=/dev/zero of="$f" bs=1M count=64 conv=fsync 2>/dev/null
fc written
for s in 5 10 15; do sleep 5; fc "+${s}s idle"; done
vm
python3 -I -c "
import os,sys
fd=os.open(sys.argv[1],os.O_RDONLY); os.posix_fadvise(fd,0,0,os.POSIX_FADV_WILLNEED); os.close(fd)" "$f"
sleep 1; fc "after WILLNEED +1s"
cat "$f" > /dev/null; fc "after a whole read"
sleep 5; fc "+5s after the read"
rm -f "$f"
