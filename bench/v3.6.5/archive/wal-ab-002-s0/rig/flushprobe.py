"""flushprobe.py <dir> <block-dev-name> <syncs> - WAL-AB-002-S0's read of what a sync costs.

Two reads, one JSON line each, on stdout:
  "sync":  <syncs> rounds of one 4 KiB pwrite at offset 0 of a file whose 64 MiB were written and
           fsync'ed first, then fdatasync - a commit's shape on a built segment. The latency of
           the pair, in us (p0, p25, p50, p90, p99, max), and the device's flushes and writes
           across the rounds, from /proc/diskstats: whether the device was sent a flush per
           sync, and whether the level shows in its time.
  "body":  a 64 MiB file written in 1 MiB chunks and fsync'ed - a built body's cost (Prewrite).
Run with `python3 -I`. Python's own cost per round is in every figure; L0's p50 is that floor.
"""
import json
import os
import sys
import time


def diskstats(dev):
    for line in open("/proc/diskstats"):
        f = line.split()
        if f[2] == dev:
            # 7: writes completed, 10: ms writing, 18: flushes completed, 19: ms flushing
            return [int(f[i]) for i in (7, 10, 18, 19)] if len(f) > 19 else [int(f[7]), int(f[10]), 0, 0]
    raise SystemExit(f"flushprobe: no {dev} in /proc/diskstats")


def pct(xs, p):
    return xs[min(len(xs) - 1, int(p / 100.0 * len(xs)))]


def main():
    d, dev, n = sys.argv[1], sys.argv[2], int(sys.argv[3])
    path = os.path.join(d, "flushprobe.bin")
    chunk = b"\0" * (1 << 20)
    page = os.urandom(4096)

    t0 = time.perf_counter()
    fd = os.open(path, os.O_RDWR | os.O_CREAT | os.O_TRUNC, 0o600)
    for i in range(64):
        os.pwrite(fd, chunk, i << 20)
    os.fsync(fd)
    body_us = (time.perf_counter() - t0) * 1e6

    a = diskstats(dev)
    lat = []
    for _ in range(n):
        s = time.perf_counter()
        os.pwrite(fd, page, 0)
        os.fdatasync(fd)
        lat.append((time.perf_counter() - s) * 1e6)
    b = diskstats(dev)
    os.close(fd)
    os.unlink(path)
    lat.sort()
    dw, dwms, dfl, dflms = (b[i] - a[i] for i in range(4))
    print(json.dumps({"read": "sync", "syncs": n,
                      "us": {k: round(pct(lat, p), 1) for k, p in
                             (("p0", 0), ("p25", 25), ("p50", 50), ("p90", 90), ("p99", 99), ("max", 100))},
                      "dev_writes": dw, "dev_write_ms": dwms, "dev_flushes": dfl, "dev_flush_ms": dflms,
                      "flushes_per_sync": round(dfl / n, 3), "writes_per_sync": round(dw / n, 3)}))
    print(json.dumps({"read": "body", "bytes": 64 << 20, "us": round(body_us, 1)}))


if __name__ == "__main__":
    main()
