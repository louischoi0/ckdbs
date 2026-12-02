#!/bin/bash
# wait_file.sh <file> <seconds>: returns when <file> exists or after <seconds>, printing the pass's last lines.
f=$1; n=$2
for _ in $(seq 1 "$n"); do [ -f "$f" ] && break; sleep 1; done
[ -f "$f" ] && echo "FOUND $f" || echo "not yet"
tail -3 "$(dirname "$f")/progress"
