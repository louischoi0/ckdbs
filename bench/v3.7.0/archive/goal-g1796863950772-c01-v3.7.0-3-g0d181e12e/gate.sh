#!/bin/bash
# Device gate (DEV-GATED, this run's form): the lone syncer (probe/fua f n, 3 s, 16 KiB writes 800 us apart) until its
# mean is under 175 us with at most one sync of 8.2 ms or more (rested reading: 142 to 145 us, 0 to 1), asked every
# 20 s, for at most $1 seconds (default 240). Prints every reading.
cd $HOME/bench-runs/g1796863950772/probe
limit=${1:-240}; t0=$(date +%s)
while :; do
  out=$(./fua work f n 3 30 16384 800)
  mean=$(echo "$out" | sed -E 's/.*mean=([0-9]+)us.*/\1/'); over=$(echo "$out" | sed -E 's/.*over8.2ms=([0-9]+).*/\1/')
  echo "GATE $(date -u +%H:%M:%S) mean=${mean}us over8.2ms=$over waited=$(( $(date +%s) - t0 ))s"
  if [ "$mean" -lt 175 ] && [ "$over" -le 1 ]; then echo "GATE PASS"; exit 0; fi
  if [ $(( $(date +%s) - t0 )) -ge $limit ]; then echo "GATE TIMEOUT: cell starts on an unrested device"; exit 1; fi
  sleep 20
done
