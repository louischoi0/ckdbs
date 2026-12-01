#!/usr/bin/env python3
"""sampler.py <port> <out.jsonl> <stop-file>: 1 Hz `sys.meta` WAL counters from a core-0 session.

The sync split's sampler (bench/v3.5.1/archive/core-scaling-sync-v3.5.1-121-g46d7334b4/sampler.py),
with the client library found through FN_TOOLS. `sys.meta` carries the
session's core's fields and the WAL counters are core 0's, so a session the
kernel put on another core reconnects until it reads them.
"""
import json, os, sys, time

sys.path.insert(0, os.environ["FN_TOOLS"])
import ckdbs_cli

port, out, stop = int(sys.argv[1]), sys.argv[2], sys.argv[3]
KEYS = ("wal_syncs", "wal_interval_syncs", "wal_group_commits", "wal_group_batches", "wal_sync_segments",
        "wal_sync_synced", "wal_append_lsn", "wal_durable_lsn", "wal_rolls")


def conn():
    for _ in range(300):
        try:
            return ckdbs_cli.ServerConnection("127.0.0.1", port, timeout=30.0)
        except Exception:
            time.sleep(0.5)


def read(c):
    rows, _ = c.rows("SELECT * FROM sys.meta")
    f = {r[1]: r[2] for r in rows or []}
    if "wal_sync_segments" not in f:
        return None
    o = {k: (int(f[k]) if f[k].lstrip("-").isdigit() else f[k]) for k in KEYS if k in f}
    w, _ = c.rows("SELECT * FROM sys.wait_stats")
    for r in w or []:
        if r[0] == "NULL" and r[1] == "commit.wal_flush":
            o["cwf_n"], o["cwf_us"] = int(r[3]), int(r[4])
    return o


fo = open(out, "a")
c = None
while not os.path.exists(stop):
    t = time.time()
    try:
        if c is None:
            c = conn()
        o = read(c)
        for _ in range(16):
            if o is not None:
                break
            c.close()
            c = conn()
            o = read(c)
        if o is None:
            c.close()
            c = None
        else:
            o["t"] = t
            fo.write(json.dumps(o) + "\n")
            fo.flush()
    except Exception as e:
        fo.write(json.dumps({"t": t, "err": str(e)}) + "\n")
        fo.flush()
        c = None
    time.sleep(max(0, 1 - (time.time() - t)))
