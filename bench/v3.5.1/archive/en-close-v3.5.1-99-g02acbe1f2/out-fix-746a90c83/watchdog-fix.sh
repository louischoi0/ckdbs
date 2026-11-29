#!/bin/bash
# watchdog.sh <out-dir> <driver args...>: every 60 s, resume the driver if its pid is gone.
out=$1; shift
while true; do
  sleep 60
  [ -e "$out/done" ] && { echo "$(date -u +%T) done" >> "$out/watchdog.log"; exit 0; }
  pid=$(cat "$out/matrix.pid" 2>/dev/null || echo 0)
  if ! { kill -0 "$pid" 2>/dev/null && tr '\0' ' ' < /proc/$pid/cmdline | grep -q en_close; }; then
    echo "$(date -u +%T) driver gone, resuming" >> "$out/watchdog.log"
    pkill -f "bin/kds_old|bin/kds_fix"; sleep 1
    nohup taskset -c 8-23 python3 "$@" >> "$out/driver.log" 2>&1 &
  else
    echo "$(date -u +%T) alive $(cat $out/status)" >> "$out/watchdog.log"
  fi
done
