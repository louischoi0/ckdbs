#!/bin/bash
# 60 s watchdog over set 4: the age of its newest progress write and whether its process lives.
D=/home/ukjin/bench-runs/key-aa-001-s6
while true; do
  sleep 60
  now=$(date +%s); newest=0
  for f in $D/log/ab4.progress $D/log/ab4.run.log $D/log/ab4.mlock.log; do [ -f $f ] && m=$(stat -c %Y $f) && [ $m -gt $newest ] && newest=$m; done
  alive=$(pgrep -f 'key-aa-001-s6/bin/ab_cell4.sh' | wc -l)
  echo "$(date -u '+%H:%M:%S') alive=$alive age=$((now - newest)) s last: $(tail -n 1 $D/log/ab4.progress 2>/dev/null)" >> $D/log/ab4.watchdog
  if grep -q 'set 4 end' $D/log/ab4.progress 2>/dev/null; then echo "$(date -u '+%H:%M:%S') done" >> $D/log/ab4.watchdog; exit 0; fi
  if [ "$alive" = 0 ]; then echo "$(date -u '+%H:%M:%S') ORPHANED: no cell process and no 'set 4 end'" >> $D/log/ab4.watchdog; exit 1; fi
done
