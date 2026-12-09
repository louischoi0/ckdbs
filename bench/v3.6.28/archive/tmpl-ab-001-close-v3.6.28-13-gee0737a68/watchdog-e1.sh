#!/bin/bash
R=$HOME/bench-runs/tmpl-ab-001-close
while pgrep -f 'tmpl-ab-001-close/run-e1.py' >/dev/null || [ ! -e $R/measure.done ]; do
  echo "$(date -u +%H:%M:%S) runner_alive=$(pgrep -fc 'tmpl-ab-001-close/run-e1.py') last: $(tail -n1 $R/progress.txt 2>/dev/null)" >> $R/watchdog.txt
  [ -e $R/measure.done ] && break
  sleep 60
done
