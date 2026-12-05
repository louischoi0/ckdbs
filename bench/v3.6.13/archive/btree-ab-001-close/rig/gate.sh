#!/bin/bash
# DEV-GATED admission: 90 s idle, then the lone-syncer probe; admit at >= 90 % of the rested
# reading 81,480 (CLAUDE.md, 2026-12-03) = 73,332 syncs / 6 s. Up to 6 tries, 60 s apart.
set -u
out=$1; need=73332
sleep 90
for i in 1 2 3 4 5 6; do
  /home/ukjin/bench-runs/gf/bin/s1_probe.sh "$out"
  n=$(tail -1 "$out" | sed -n 's/.*lone syncer: \([0-9]*\) syncs.*/\1/p')
  echo "$(date -u +%T) gate try $i: ${n:-?} syncs (need $need)" >> "$out"
  [ -n "$n" ] && [ "$n" -ge $need ] && exit 0
  sleep 60
done
exit 1
