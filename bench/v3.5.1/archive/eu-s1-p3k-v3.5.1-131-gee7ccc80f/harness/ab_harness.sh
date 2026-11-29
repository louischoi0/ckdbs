#!/bin/bash
# ab_harness.sh <tools-dir>: cache on vs off, dump mode, three seeds.
set -u
B=$HOME/bench-runs/eu-s1; T=$1; cd "$B"
for mode in cache nocache; do
  if [ "$mode" = cache ]; then port=15831; extra=""; else port=15832; extra=nocache; fi
  for seed in 2 3 4; do
    ./serve.sh "$B/d-$mode" $port 1 0-1 $extra || exit 1
    timeout 300 python3 -I harness.py $port $seed 1500 "$T" dump > "out-$mode-$seed.txt" 2>&1
    [ $seed = 4 ] || { kill "$(cat "$B/d-$mode/pid")"; sleep 1; }
  done
  python3 "$T/ckdbs_cli.py" --port $port \
    "SELECT calls, compile_us, cpu_us, shape_text FROM sys.statement_stats WHERE kind = 'SELECT' AND calls > 100" \
    > "stats-$mode.txt" 2>&1
  kill "$(cat "$B/d-$mode/pid")"
  sleep 1
done
for seed in 2 3 4; do
  if cmp -s "out-cache-$seed.txt" "out-nocache-$seed.txt"; then
    echo "seed $seed identical ($(wc -l < "out-cache-$seed.txt") lines)"
  else
    echo "seed $seed DIFFERS"; diff "out-cache-$seed.txt" "out-nocache-$seed.txt" | head -6
  fi
done
