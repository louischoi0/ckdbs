#!/bin/bash
# watch.sh <done-file> <heartbeat-file> <stall-minutes> <driver> [args...]
# Launches the driver and checks it every 60 s by its pid file and the
# heartbeat file's mtime (never a process pattern). A driver that is gone or
# whose heartbeat has not moved for <stall-minutes> is killed and launched
# again; the driver resumes from its own results file. Exits when <done-file>
# exists, or after 4 launches. <stall-minutes> must exceed the driver's longest
# gap between two heartbeats (one cell, for run.sh).
set -u
done_f=$1; hb=$2; stall=$3; shift 3
log=${done_f%.done}.watch.log; pidf=${done_f%.done}.pid
# The driver's log is opened here, before the driver makes its own directory.
mkdir -p "$(dirname "$done_f")"
launches=0
launch() {
  launches=$((launches + 1))
  [ "$launches" -gt 4 ] && { echo "$(date -u +%FT%TZ) 4 launches; giving up" >> "$log"; exit 1; }
  setsid nohup "$@" >> "${done_f%.done}.driver.log" 2>&1 &
  echo $! > "$pidf"; echo "$(date -u +%FT%TZ) launched $!" >> "$log"
}
[ -e "$done_f" ] && exit 0
launch "$@"
while true; do
  sleep 60
  [ -e "$done_f" ] && { echo "$(date -u +%FT%TZ) done" >> "$log"; exit 0; }
  pid=$(cat "$pidf")
  age=$(( $(date +%s) - $(stat -c %Y "$hb" 2>/dev/null || date +%s) ))
  if ! kill -0 "$pid" 2>/dev/null || [ "$age" -gt $((stall * 60)) ]; then
    echo "$(date -u +%FT%TZ) orphaned (pid $pid, heartbeat age ${age}s); resuming" >> "$log"
    kill -TERM -- "-$pid" 2>/dev/null; sleep 2; kill -KILL -- "-$pid" 2>/dev/null
    launch "$@"
  fi
done
