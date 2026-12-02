#!/usr/bin/env python3
"""devsample.py <out.jsonl> <stop-file> <device>

What the block device did, a line a second, read without privilege: the
device's row of /proc/diskstats - writes completed, sectors written, time
writing, cache flush requests completed, time flushing, and time with I/O in
flight (Documentation/admin-guide/iostats.rst: fields 5, 7, 8, 10, 16 and 17
after the device's name).

A flush request here is one cache flush the block layer issued to the device
(several callers' flushes can be served by one); its time is the device's own,
with no writeback and no filesystem in it.

A line is {"t", "w_ios", "w_sectors", "w_ms", "io_ms", "f_ios", "f_ms"}; the
counters are cumulative, a reader takes deltas (devsumm.py).
"""
import json, os, sys, time

out, stop, dev = sys.argv[1], sys.argv[2], sys.argv[3]


def disk():
    for line in open("/proc/diskstats"):
        f = line.split()
        if f[2] == dev and len(f) >= 20:
            return {"w_ios": int(f[7]), "w_sectors": int(f[9]), "w_ms": int(f[10]), "io_ms": int(f[12]),
                    "f_ios": int(f[18]), "f_ms": int(f[19])}
    return {}


fo = open(out, "a")
while not os.path.exists(stop):
    t = time.time()
    o = disk()
    o["t"] = t
    fo.write(json.dumps(o, separators=(",", ":")) + "\n")
    fo.flush()
    time.sleep(max(0, 1 - (time.time() - t)))
