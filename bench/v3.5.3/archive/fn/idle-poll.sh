#!/bin/bash
# idle-poll.sh <run-dir> <cores> <durability>: what an idle server's reactors
# ask of epoll_wait. A fresh server with no client, 5 s under
# `strace -f -e trace=epoll_wait`, then a histogram of (timeout argument,
# events returned) over the trace. FN-S4's follow-up to idle16-strace.
set -u
d=$1 cores=$2 dur=$3
BIN=${FN_BIN:-$HOME/bench-runs/fn/bin}
rm -rf "$d"; mkdir -p "$d/data"
{ echo "data_file = $d/data/kds.db"; echo "cores = $cores"; echo "port = 15811"; echo "durability = $dur"
  echo "log_dir = $d/data"; echo "log_file = kds.log"; echo "log_level = warn"; echo "buffer_pool_frames = 262144"; } > "$d/kds.conf"
taskset -c 0-$((cores - 1)) nohup strace -f -e trace=epoll_wait -o "$d/trace.txt" "$BIN/kds_server" --config "$d/kds.conf" > "$d/data/stdout.log" 2>&1 &
spid=$!
sleep 6
kpid=$(pgrep -P "$spid" | head -n 1)
kill "$kpid" 2>/dev/null; wait "$spid" 2>/dev/null
# "<tid> epoll_wait(<fd>, [...], <max>, <timeout>) = <n>", possibly split
# into "<unfinished ...>" and "<... epoll_wait resumed>" halves.
python3 -I - "$d/trace.txt" > "$d/histogram.txt" <<'EOF'
import collections, re, sys
h = collections.Counter(); pending = {}; tids = set()
for line in open(sys.argv[1]):
    tid, rest = line.split(None, 1)
    tids.add(tid)
    m = re.search(r"epoll_wait\(\d+, .*?, \d+, (-?\d+)(\) += (\d+)| <unfinished)", rest)
    if m:
        if m.group(3) is None: pending[tid] = m.group(1)
        else: h[(m.group(1), m.group(3))] += 1
        continue
    m = re.search(r"epoll_wait resumed>.*\) += (\d+)", rest)
    if m and tid in pending:
        h[(pending.pop(tid), m.group(1))] += 1
print(f"threads seen {len(tids)}; calls {sum(h.values())}")
for (timeout, n), c in h.most_common(12):
    print(f"timeout_ms={timeout} events={n}: {c}")
EOF
rm -rf "$d/data"; gzip -f "$d/trace.txt"
cat "$d/histogram.txt"
