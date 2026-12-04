#!/bin/bash
# s0_verify.sh <out-dir> - WAL-AB-002-S0's verification of the DEV-FIXED rig (the order's
# section 6, S0), run as ukjin once install-devfixed.sh is in place. No server runs.
# For each cache mode (wt, wc) and level (L0, L100, L1000), on a device made new:
#   1. the read-back: `kds-devfixed status` (R2: the level read from the device, not assumed);
#   2. the delay on a write and on a flush: flushprobe.py's 2,000 syncs and one 64 MiB body;
#   3. data read back after a remount: 256 MiB of random bytes, sha256 before and after;
#   4. the device's memory: MemFree and the kswapd/direct reclaim counters before, after 4 GiB
#      written and synced, and after it is removed (discard gives the blocks back).
# One line a read into <out-dir>/verify.jsonl; the commands' own output into verify.log.
set -u
OUT=$1
HERE=$(cd "$(dirname "$0")" && pwd)
MNT=/mnt/kds-devfixed
mkdir -p "$OUT"
log() { echo "$(date -u +%FT%TZ) $*" >> "$OUT/verify.log"; }
mem() {
  python3 -I - "$1" "$2" "$3" >> "$OUT/verify.jsonl" <<'PY'
import json, sys
m = {l.split(":")[0]: int(l.split()[1]) for l in open("/proc/meminfo")}
v = {l.split()[0]: int(l.split()[1]) for l in open("/proc/vmstat")}
keys = ("pgscan_kswapd", "pgsteal_kswapd", "pgscan_direct", "pgsteal_direct", "workingset_refault_file")
print(json.dumps({"read": "mem", "mode": sys.argv[1], "level": sys.argv[2], "at": sys.argv[3],
                  "MemFree_kB": m["MemFree"], "MemAvailable_kB": m["MemAvailable"],
                  "Cached_kB": m["Cached"], **{k: v.get(k, 0) for k in keys}}))
PY
}
sudo -n /usr/local/sbin/kds-devfixed status > /dev/null || { echo "kds-devfixed is not installed (install-devfixed.sh)" >&2; exit 1; }
uname -r > "$OUT/kernel.txt"; sha256sum /usr/local/sbin/kds-devfixed "$HERE/devfixed.sh" > "$OUT/rig-sha256.txt"
for mode in wt wc; do
  for level in L0 L100 L1000; do
    log "== $mode $level"
    mem "$mode" "$level" before-up
    st=$(sudo -n /usr/local/sbin/kds-devfixed up "$level" "$mode" 2>> "$OUT/verify.log") || { log "up failed"; continue; }
    log "$st"
    dev=$(echo "$st" | sed -nE 's/.*dev=\/dev\/([a-z0-9]+) .*/\1/p')
    [ -n "$dev" ] || { log "no device in the read-back"; sudo -n /usr/local/sbin/kds-devfixed down >> "$OUT/verify.log" 2>&1; continue; }
    python3 -I -c 'import json,sys; print(json.dumps({"read":"status","mode":sys.argv[1],"level":sys.argv[2],"line":sys.argv[3]}))' \
      "$mode" "$level" "$st" >> "$OUT/verify.jsonl"
    python3 -I "$HERE/flushprobe.py" "$MNT" "$dev" 2000 2>> "$OUT/verify.log" |
      python3 -I -c 'import json,sys
for l in sys.stdin:
    o=json.loads(l); o["mode"]=sys.argv[1]; o["level"]=sys.argv[2]; print(json.dumps(o))' "$mode" "$level" >> "$OUT/verify.jsonl"
    # 3. read back after a remount
    head -c $((256 << 20)) /dev/urandom > "$MNT/readback.bin"; sync -f "$MNT/readback.bin"
    s1=$(sha256sum < "$MNT/readback.bin")
    sudo -n /usr/local/sbin/kds-devfixed remount >> "$OUT/verify.log" 2>&1
    s2=$(sha256sum < "$MNT/readback.bin" 2>/dev/null || echo missing)
    python3 -I -c 'import json,sys; print(json.dumps({"read":"remount","mode":sys.argv[1],"level":sys.argv[2],"same":sys.argv[3]==sys.argv[4]}))' \
      "$mode" "$level" "$s1" "$s2" >> "$OUT/verify.jsonl"
    rm -f "$MNT/readback.bin"
    # 4. memory
    mem "$mode" "$level" up
    dd if=/dev/zero of="$MNT/fill.bin" bs=1M count=4096 conv=fsync status=none
    mem "$mode" "$level" after-4GiB
    rm -f "$MNT/fill.bin"; sync -f "$MNT"; sleep 2
    mem "$mode" "$level" after-remove
    sudo -n /usr/local/sbin/kds-devfixed down >> "$OUT/verify.log" 2>&1
    mem "$mode" "$level" after-down
  done
done
log "finished"
