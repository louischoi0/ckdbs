#!/bin/bash
# GF-S0, the order's section 2 (g): does the manual's own archive_command,
# `cp %p <archive>/%f` (manual/server/backup-restore.md), leave the archived
# copy sharing extents with the live segment file on this host's filesystem?
# An 8 MiB file written through and synced, copied by plain `cp` beside it,
# then one 4 KiB block of the source overwritten: the extent flags before and
# after (`filefrag -v`, FIEMAP), and the link counts.
set -u
RUN=${1:-/home/ukjin/bench-runs/gf/s0/reflink}
rm -rf "$RUN"; mkdir -p "$RUN/wal" "$RUN/archive"
{
  date -u '+%F %T UTC'
  cp --version | head -1
  df -T "$RUN" | tail -1
  xfs_info "$(df --output=target "$RUN" | tail -1)" 2>/dev/null | grep -o "reflink=[01]"
  dd if=/dev/zero of="$RUN/wal/seg.log" bs=1M count=8 conv=fsync 2> /dev/null
  cp "$RUN/wal/seg.log" "$RUN/archive/seg.log"; sync "$RUN/archive/seg.log"
  echo "after cp: links source $(stat -c %h "$RUN/wal/seg.log") copy $(stat -c %h "$RUN/archive/seg.log"); inodes $(stat -c %i "$RUN/wal/seg.log") $(stat -c %i "$RUN/archive/seg.log")"
  echo "source extents:"; filefrag -v "$RUN/wal/seg.log" | sed -n '4,$p'
  echo "copy extents:"; filefrag -v "$RUN/archive/seg.log" | sed -n '4,$p'
  dd if=/dev/urandom of="$RUN/wal/seg.log" bs=4096 count=1 seek=16 conv=notrunc,fsync 2> /dev/null
  echo "source extents after one 4 KiB overwrite at 64 KiB:"; filefrag -v "$RUN/wal/seg.log" | sed -n '4,$p'
  ln "$RUN/wal/seg.log" "$RUN/archive/seg.linked"
  echo "after ln: links source $(stat -c %h "$RUN/wal/seg.log")"
} > "$RUN/out.txt" 2>&1
cat "$RUN/out.txt"
