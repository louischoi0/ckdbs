#!/usr/bin/env python3
"""gcsample.py <port> <out.jsonl> <stop-file> <server-pid> <tools-dir>

1 Hz readings of one GC cell, from one session beside the harness:

- `sys.commit_wait_spans` and `sys.commit_wait_span_histogram`, whole (every
  core's rows and the instance's device rows are in one read);
- `sys.meta`'s fields under the prefixes in KEEP, with the core the session
  is on (`sys.meta` carries the session's core's fields; the WAL's roll and
  append fields are the instance's);
- `sys.wait_stats`' rows for three events, by core;
- every server thread's name, last CPU and schedstat (on-CPU ns, run-queue
  wait ns, timeslices): the writer thread's run delay is H7's figure.

A line is {"t", "spans", "hist", "meta", "waits", "threads"}; a failed read
is {"t", "err"}.
"""
import json, os, sys, time

port, out, stop, pid, tools = int(sys.argv[1]), sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5]
sys.path.insert(0, tools)
import ckdbs_cli  # noqa: E402

KEEP = ("wal_", "cwf_", "contention_wal_", "contention_syncs_", "contention_drain_", "sched_", "load_c", "core")
EVENTS = ("commit.wal_flush", "sched.run_queue", "app.lock_wait")


def num(s):
    return None if s == "NULL" else int(s)


def conn():
    for _ in range(300):
        try:
            return ckdbs_cli.ServerConnection("127.0.0.1", port, timeout=30.0)
        except Exception:
            time.sleep(0.5)


def threads():
    o, base = {}, f"/proc/{pid}/task"
    for tid in os.listdir(base):
        try:
            name = open(f"{base}/{tid}/comm").read().strip()
            run, wait, slices = open(f"{base}/{tid}/schedstat").read().split()
            stat = open(f"{base}/{tid}/stat").read()
            cpu = int(stat[stat.rindex(")") + 2:].split()[36])
        except (OSError, ValueError):
            continue
        o[tid] = [name, cpu, int(run), int(wait), int(slices)]
    return o


def read(c):
    o = {}
    rows, _ = c.rows("SELECT core, span, count, total_us, max_us FROM sys.commit_wait_spans")
    o["spans"] = [[num(r[0]), r[1], int(r[2]), int(r[3]), int(r[4])] for r in rows]
    rows, _ = c.rows("SELECT core, span, bucket, count, bytes FROM sys.commit_wait_span_histogram")
    o["hist"] = [[num(r[0]), r[1], int(r[2]), int(r[3]), num(r[4])] for r in rows]
    rows, _ = c.rows("SELECT * FROM sys.meta")
    o["meta"] = {r[1]: r[2] for r in rows if r[1].startswith(KEEP)}
    rows, _ = c.rows("SELECT core, event, count, total_us FROM sys.wait_stats")
    o["waits"] = [[num(r[0]), r[1], int(r[2]), int(r[3])] for r in rows if r[1] in EVENTS]
    o["threads"] = threads()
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
