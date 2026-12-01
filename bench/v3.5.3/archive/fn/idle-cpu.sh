#!/bin/bash
# idle-cpu.sh <run-dir> <cores> <durability>: the CPU an idle server uses, with
# no tracer. A fresh server and no client; two per-thread snapshots 5 s apart,
# 2 s after the port answers. Prints user and system time as a percentage of
# one CPU, summed over the server's threads, and the busiest threads.
set -u
d=$1 cores=$2 dur=$3
BIN=${FN_BIN:-$HOME/bench-runs/fn/bin}
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$d"; mkdir -p "$d/data"
{ echo "data_file = $d/data/kds.db"; echo "cores = $cores"; echo "port = 15811"; echo "durability = $dur"
  echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 262144"; } > "$d/kds.conf"
taskset -c 0-$((cores - 1)) nohup "$BIN/kds_server" --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
kpid=$!
for _ in $(seq 1 150); do (exec 3<>/dev/tcp/127.0.0.1/15811) 2>/dev/null && break; sleep 0.2; done
sleep 2
taskset -c 16-23 python3 -I "$HERE/threads.py" "$kpid" > "$d/threads.a.json"
sleep 5
taskset -c 16-23 python3 -I "$HERE/threads.py" "$kpid" > "$d/threads.b.json"
kill "$kpid"; wait "$kpid" 2>/dev/null
rm -rf "$d/data"
python3 -I - "$d" "$cores" "$dur" <<'EOF'
import json, sys
d = sys.argv[1]
a, b = json.load(open(d + "/threads.a.json")), json.load(open(d + "/threads.b.json"))
dt, hz = b["t"] - a["t"], a["hz"]
rows = sorted(((v["utime"] - a["threads"][t]["utime"]) / hz / dt * 100, (v["stime"] - a["threads"][t]["stime"]) / hz / dt * 100)
              for t, v in b["threads"].items() if t in a["threads"])
print(f"cores={sys.argv[2]} durability={sys.argv[3]} idle {dt:.1f} s: threads {len(rows)}, user {sum(r[0] for r in rows):.1f} % of one CPU, "
      f"system {sum(r[1] for r in rows):.1f} %; busiest five (user, system): {[(round(u, 1), round(s, 1)) for u, s in rows[-5:]]}")
EOF
