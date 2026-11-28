#!/bin/bash
# 60 s watchdog: restarts drive.py if its pid is gone and the run is not done
R=$HOME/er-close-run
while [ ! -e $R/done ]; do
  sleep 60
  age=$(( $(date +%s) - $(stat -c %Y $R/status) ))
  pid=$(cat $R/drive.pid)
  alive=n; [ -d /proc/$pid ] && alive=y
  echo "$(date -u +%T) age=$age pid_alive=$alive" >> $R/watch.log
  if [ $alive = n ] && [ ! -e $R/done ]; then
    echo "$(date -u +%T) RESTART" >> $R/watch.log
    nohup python3 $R/drive.py >> $R/drive.log 2>&1 &
  fi
done
