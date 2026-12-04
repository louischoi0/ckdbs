#!/bin/bash
# devfixed.sh - the DEV-FIXED device of WAL-AB-002 (CLAUDE.md, "A measurement names its
# method"; instructions/v3.6.0/workorder-wal-ab-002-pool-read-on-a-fixed-device.md section 2).
# Runs as root, through the sudoers line install-devfixed.sh puts in place, from a root-owned
# copy at /usr/local/sbin/kds-devfixed. It takes no path and no size from its caller: the
# device's name, size and mount point are fixed below; only a level and a cache mode are
# chosen, each from a closed list.
#
#   kds-devfixed up <L0|L100|L1000> <wt|wc>   the device made new: any earlier one torn down,
#                                             a memory-backed null_blk created through
#                                             configfs, XFS made on it, mounted, given to the
#                                             caller; prints the read-back (`status`)
#   kds-devfixed down                         unmounted and removed; its memory is freed
#   kds-devfixed remount                      unmounted and mounted again (R1: read-back)
#   kds-devfixed status                       one line: what the device reads back
#
# The level is the completion delay of every request (`completion_nsec`, `irqmode=2`, a
# timer); L0 completes inline (`irqmode=0`), no timer. `wt` is write-through
# (`cache_size=0`): the device has no volatile cache, the block layer sends it no flush, and
# a sync waits on its writes' completions alone. `wc` gives it a volatile cache of 1 GiB
# (`cache_size`, FUA on): a sync's flush is a request the device completes - whether it is
# delayed is S0's test. `discard` is on and XFS mounted with it, so a file's blocks are
# given back to memory when it is removed.
set -eu
NAME=kdsfixed
SIZE_MB=8192
CACHE_MB=1024
MNT=/mnt/kds-devfixed   # root's path: none a caller can turn into a symlink
CFG=/sys/kernel/config/nullb/$NAME
[ "$(id -u)" = 0 ] || { echo "devfixed: run as root (sudo -n kds-devfixed ...)" >&2; exit 2; }
owner=${SUDO_UID:-0}:${SUDO_GID:-0}

# The disk's name: kernels that name a configfs-made disk after its directory give
# /dev/$NAME, older ones /dev/nullb<index>. Read from sysfs, which add_disk fills before
# `power` returns, so the name is never guessed.
dev_of() {
  if [ -e "/sys/block/$NAME" ]; then echo "/dev/$NAME"
  else echo "/dev/nullb$(cat "$CFG/index")"; fi
}

down() {
  # A server the caller just killed (-9, unwaited) can hold the mount for a moment: 5 s of
  # tries, then a refusal, never a lazy unmount.
  if mountpoint -q "$MNT"; then
    for _ in $(seq 1 20); do umount "$MNT" 2>/dev/null && break; sleep 0.25; done
    if mountpoint -q "$MNT"; then echo "devfixed: $MNT is busy" >&2; exit 1; fi
  fi
  if [ -d "$CFG" ]; then
    echo 0 > "$CFG/power" 2>/dev/null || true
    rmdir "$CFG"
  fi
}

status() {
  [ -d "$CFG" ] || { echo "devfixed: none"; return 0; }
  dev=$(dev_of); b=$(basename "$dev")
  printf 'devfixed: dev=%s power=%s size_mb=%s memory_backed=%s blocksize=%s irqmode=%s completion_nsec=%s cache_size_mb=%s discard=%s write_cache=%s fua=%s mounted=%s fs=%s\n' \
    "$dev" "$(cat "$CFG/power")" "$(cat "$CFG/size")" "$(cat "$CFG/memory_backed")" \
    "$(cat "$CFG/blocksize")" "$(cat "$CFG/irqmode")" "$(cat "$CFG/completion_nsec")" \
    "$(cat "$CFG/cache_size")" "$(cat "$CFG/discard")" \
    "$(tr ' ' _ < "/sys/block/$b/queue/write_cache" 2>/dev/null || echo -)" \
    "$(cat "/sys/block/$b/queue/fua" 2>/dev/null || echo -)" \
    "$(mountpoint -q "$MNT" && echo yes || echo no)" \
    "$(findmnt -n -o FSTYPE,OPTIONS "$MNT" 2>/dev/null | tr ' ' , || echo -)"
}

up() {
  case "$1" in L0) nsec=0; irq=0 ;; L100) nsec=100000; irq=2 ;; L1000) nsec=1000000; irq=2 ;;
    *) echo "devfixed: level is L0, L100 or L1000" >&2; exit 2 ;; esac
  case "$2" in wt) cache=0 ;; wc) cache=$CACHE_MB ;;
    *) echo "devfixed: cache mode is wt or wc" >&2; exit 2 ;; esac
  down
  # nr_devices=0: the module's own default device is not made; ours is configfs's.
  modprobe null_blk nr_devices=0
  mountpoint -q /sys/kernel/config || mount -t configfs none /sys/kernel/config
  mkdir "$CFG"
  echo "$SIZE_MB" > "$CFG/size"
  echo 1 > "$CFG/memory_backed"
  echo 4096 > "$CFG/blocksize"
  echo 2 > "$CFG/queue_mode"
  echo "$irq" > "$CFG/irqmode"
  echo "$nsec" > "$CFG/completion_nsec"
  echo "$cache" > "$CFG/cache_size"
  echo 1 > "$CFG/discard"
  echo 1 > "$CFG/power"
  dev=$(dev_of)
  for _ in $(seq 1 50); do [ -b "$dev" ] && break; sleep 0.1; done
  [ -b "$dev" ] || { echo "devfixed: $dev did not appear" >&2; exit 1; }
  mkfs.xfs -q -f "$dev"
  mkdir -p "$MNT"
  mount -o discard,noatime "$dev" "$MNT"
  chown "$owner" "$MNT"
  status
}

case "${1:-}" in
  up) [ $# = 3 ] || { echo "usage: up <L0|L100|L1000> <wt|wc>" >&2; exit 2; }; up "$2" "$3" ;;
  down) down; echo "devfixed: down" ;;
  remount) [ -d "$CFG" ] || { echo "devfixed: none" >&2; exit 1; }
           umount "$MNT"; mount -o discard,noatime "$(dev_of)" "$MNT"; status ;;
  status) status ;;
  *) echo "usage: kds-devfixed up <L0|L100|L1000> <wt|wc> | down | remount | status" >&2; exit 2 ;;
esac
