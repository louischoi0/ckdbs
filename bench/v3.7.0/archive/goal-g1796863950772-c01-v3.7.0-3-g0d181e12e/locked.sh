#!/bin/bash
# usage: locked.sh measure|build <label> <command...> - runs under the host's measurement lock, records the wait.
mode=$1; label=$2; shift 2
R=$HOME/bench-runs/g1796863950772
req=$(date +%s)
stamp=$(mktemp -p $R .start.XXXXXX)
/home/ukjin/workspaces/orchestration/bin/mlock $mode -- bash -c 'date +%s > "$0"; exec "$@"' "$stamp" "$@"
rc=$?
start=$(cat "$stamp" 2>/dev/null); rm -f "$stamp"
echo "$(date -u +%H:%M:%S) $mode $label requested=$req started=${start:-none} waited_s=$(( ${start:-$req} - req )) ran_s=$(( $(date +%s) - ${start:-$req} )) rc=$rc" >> $R/lockwait.txt
exit $rc
