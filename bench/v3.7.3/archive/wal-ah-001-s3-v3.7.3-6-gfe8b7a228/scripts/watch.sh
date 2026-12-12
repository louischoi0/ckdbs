#!/bin/bash
# usage: watch.sh <stage log> - a 60 s watchdog: prints when the log has not grown for 180 s, ends when it says CELLS DONE.
f=$1; last=-1; still=0
while true; do
  sleep 60
  if grep -q "CELLS DONE" "$f" 2>/dev/null; then echo "WATCH done $(date -u +%H:%M:%S)"; exit 0; fi
  n=$(stat -c %s "$f" 2>/dev/null || echo 0)
  if [ "$n" = "$last" ]; then still=$((still+60)); else still=0; fi
  last=$n
  if [ $still -ge 300 ]; then echo "WATCH stalled ${still}s $(date -u +%H:%M:%S): $(tail -1 "$f")"; fi
done
