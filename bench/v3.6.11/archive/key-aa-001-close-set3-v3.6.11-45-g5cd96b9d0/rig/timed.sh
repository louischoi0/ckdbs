#!/bin/sh
# Runs a close script and appends its wall time to log/times.txt: $1 a label, the rest the command.
label=$1; shift
s=$(date +%s)
"$@"
rc=$?
e=$(date +%s)
echo "$label $((e - s)) s rc=$rc ($(date -u '+%H:%M:%S UTC'))" >> /home/ukjin/bench-runs/key-aa-001-s6/log/times.txt
tail -1 /home/ukjin/bench-runs/key-aa-001-s6/log/times.txt
