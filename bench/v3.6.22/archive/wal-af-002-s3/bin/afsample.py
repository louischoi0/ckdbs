#!/usr/bin/env python3
"""afsample.py <port> <out.jsonl> <stop-file> <tools-dir>

1 Hz readings of one WAL-AF-001 spike cell, from one session beside the harness (GE's gesample.py
less the threads, plus the checkpoints):

- `sys.commit_wait_spans` and `sys.commit_wait_span_histogram`, whole;
- `sys.meta`'s fields under the prefixes in KEEP;
- `sys.checkpoints`, whole, with its column names (a base binary has fewer columns).

A line is {"t", "spans", "hist", "meta", "ckpt_cols", "ckpt"}; a failed read is {"t", "err"}.
"""
import json, os, sys, time

port, out, stop, tools = int(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4]
sys.path.insert(0, tools)
import ckdbs_cli  # noqa: E402

KEEP = ("wal_", "cwf_", "contention_wal_", "contention_syncs_", "contention_checkpoint", "contention_data",
        "checkpoint", "core")


CK = ["seq", "core", "duration_us", "steps", "pages_flushed", "dirty_at_start", "log_wait_us", "data_wait_us"]
CK_S1 = ["log_syncs_beside_data", "log_sync_beside_data_us", "commits", "commit_sync_us"]


def num(s):
    return None if s == "NULL" else int(s)


def conn():
    for _ in range(300):
        try:
            return ckdbs_cli.ServerConnection("127.0.0.1", port, timeout=30.0)
        except Exception:
            time.sleep(0.5)


def read(c):
    o = {}
    rows, _ = c.rows("SELECT core, span, count, total_us, max_us FROM sys.commit_wait_spans")
    o["spans"] = [[num(r[0]), r[1], int(r[2]), int(r[3]), int(r[4])] for r in rows]
    rows, _ = c.rows("SELECT core, span, bucket, count, bytes FROM sys.commit_wait_span_histogram")
    o["hist"] = [[num(r[0]), r[1], int(r[2]), int(r[3]), num(r[4])] for r in rows]
    rows, _ = c.rows("SELECT * FROM sys.meta")
    o["meta"] = {r[1]: r[2] for r in rows if r[1].startswith(KEEP)}
    cols = CK + CK_S1
    rows, _ = c.rows("SELECT " + ", ".join(cols) + " FROM sys.checkpoints")
    if rows is None:  # a binary from before WAL-AF-001-S1
        cols = CK
        rows, _ = c.rows("SELECT " + ", ".join(cols) + " FROM sys.checkpoints")
    o["ckpt_cols"] = cols
    o["ckpt"] = [[int(v) for v in r] for r in rows]
    return o


fo = open(out, "a")
c = None
while not os.path.exists(stop):
    t = time.time()
    try:
        if c is None:
            c = conn()
        o = read(c)
        o["t"] = t
        fo.write(json.dumps(o, separators=(",", ":")) + "\n")
    except Exception as e:  # the server is gone, or a read was refused: say so and go on
        fo.write(json.dumps({"t": t, "err": str(e)}) + "\n")
        c = None
    fo.flush()
    time.sleep(max(0, 1 - (time.time() - t)))
