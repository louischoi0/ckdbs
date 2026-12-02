#!/bin/bash
# The device's state, read by the lone syncer for 6 s (GE-S2's syncbench, phase "one"; GE-S3's
# s3_probe.sh with GF's paths), the block device's counters beside it. A line into <out>.
set -u
out=$1; d=/home/ukjin/bench-runs/gf/s1probe; mkdir -p "$d"
a=$(grep " nvme0n1 " /proc/diskstats)
taskset -c 0-7 /home/ukjin/bench-runs/gf/bin/syncbench4 "$d" 6 4096 200 one > "$d/one.json" 2> "$d/err"
b=$(grep " nvme0n1 " /proc/diskstats)
python3 -I - "$d/one.json" "$a" "$b" >> "$out" <<'PY'
import json, sys, time
a, b = sys.argv[2].split(), sys.argv[3].split()
d = lambda i: int(b[i]) - int(a[i])
for l in open(sys.argv[1]):
    o = json.loads(l)
    if "hist" in o:
        n = sum(o["hist"])
        long_ = sum(o["hist"][13:])
        print(time.strftime("%H:%M:%S", time.gmtime()), "lone syncer: %d syncs in %.1f s, 8.2 ms and over %d; device: %d flushes, %.0f us a flush, %d us a write" % (
            n, (o["t1"] - o["t0"]), long_, d(18), 1000.0 * d(19) / max(d(18), 1), 1000.0 * d(10) / max(d(7), 1)), json.dumps({k: o[k] for k in o if k not in ("hist", "hist_us")})[:300])
PY
