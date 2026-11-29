#!/bin/bash
# text_harness.sh <tools> <cores> <cpus>: prepared (cache live) against text, seeds 5-8.
set -u
B=$HOME/bench-runs/eu-s1; T=$1
for seed in 5 6 7 8; do
  "$B/serve.sh" "$B/t-$seed" 15834 "$2" "$3" || exit 1
  (cd "$B" && timeout 300 python3 -I harness.py 15834 $seed 2000 "$T") | tail -4
  kill "$(cat "$B/t-$seed/pid")"; sleep 1
done
