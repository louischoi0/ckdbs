#!/bin/bash
# evprobe.sh <tools>: load scenario 2 on the current-tree release, run evprobe.py.
set -u
B=$HOME/bench-runs/eu-close; T=$1
d=$B/ev-s0; rm -rf "$d"; mkdir -p "$d/data"
printf 'data_file = %s/data/kds.db\ncores = 1\nport = 15861\ndurability = group\nlog_dir = %s/data\nlog_file = kds.log\nlog_level = warn\nbuffer_pool_frames = 262144\n' "$d" "$d" > "$d/kds.conf"
taskset -c 0-1 "$B/bin/kds_fix" --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
pid=$!
for _ in $(seq 1 100); do (exec 3<>/dev/tcp/127.0.0.1/15861) 2>/dev/null && break; sleep 0.1; done
taskset -c 16-23 "$B/bin/eqbench" --engine kds --kds 127.0.0.1:15861 --scenario s2 --seed 1 --json "$d/s2.json" > "$d/s2.out" 2> "$d/s2.err"
echo "eqbench rc=$?"
taskset -c 16-23 python3 "$B/evprobe.py" 15861 "$T"
kill $pid; wait $pid 2>/dev/null; rm -rf "$d/data/kds.db"*
