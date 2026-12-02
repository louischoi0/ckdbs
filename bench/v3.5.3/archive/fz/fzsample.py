#!/usr/bin/env python3
"""fzsample.py <engine kds|pg> <port|cgroup-dir> <out.jsonl> <stop-file> <server-pid|-> <tools-dir>

1 Hz readings of one FZ cell, from beside the harness:

- kds: `sys.run_queue_waits` whole (FZ-S1: every core's parts and polls),
  `sys.wait_stats`' rows for four events by core, `sys.meta`'s `load_c*`
  fields (sessions, moves and heads a core, every core's) and the reading
  session's `sched_*` fields, and every server thread's name and schedstat
  (on-CPU ns, OS run-queue wait ns, timeslices);
- pg: every process in the container's cgroup, its comm and schedstat.

A line is {"t", ...}; a failed read is {"t", "err"}.
"""
import json, os, sys, time

engine, where, out, stop, pid, tools = sys.argv[1:7]
EVENTS = ("commit.wal_flush", "sched.run_queue", "app.lock_wait", "cpu.on_cpu")
KEEP = ("load_c", "sched_", "core")


def num(s):
    return None if s == "NULL" else int(s)


def schedstat(path):
    run, wait, slices = open(f"{path}/schedstat").read().split()
    return [open(f"{path}/comm").read().strip(), int(run), int(wait), int(slices)]


def kds_threads():
    o, base = {}, f"/proc/{pid}/task"
    for tid in os.listdir(base):
        try:
            o[tid] = schedstat(f"{base}/{tid}")
        except (OSError, ValueError):
            continue
    return o


def pg_procs():
    # Every cgroup under the container's scope: podman puts the processes
    # in a `container/` child, and the scope's own `cgroup.procs` is empty.
    o = {}
    for d, _, files in os.walk(where):
        if "cgroup.procs" not in files:
            continue
        for p in open(f"{d}/cgroup.procs").read().split():
            try:
                o[p] = schedstat(f"/proc/{p}")
            except (OSError, ValueError):
                continue
    return o


if engine == "kds":
    sys.path.insert(0, tools)
    import ckdbs_cli  # noqa: E402

    def conn():
        for _ in range(300):
            try:
                return ckdbs_cli.ServerConnection("127.0.0.1", int(where), timeout=30.0)
            except Exception:
                time.sleep(0.5)

    def read(c):
        o = {}
        rows, _ = c.rows("SELECT core, part, count, total_us, max_us FROM sys.run_queue_waits")
        o["rq"] = [[num(r[0]), r[1], int(r[2]), int(r[3]), int(r[4])] for r in rows]
        rows, _ = c.rows("SELECT core, event, count, total_us FROM sys.wait_stats")
        o["waits"] = [[num(r[0]), r[1], int(r[2]), int(r[3])] for r in rows if r[1] in EVENTS]
        rows, _ = c.rows("SELECT * FROM sys.meta")
        o["meta"] = {r[1]: r[2] for r in rows if r[1].startswith(KEEP)}
        o["threads"] = kds_threads()
        return o

fo = open(out, "a")
c = None
while not os.path.exists(stop):
    t = time.time()
    try:
        if engine == "kds":
            if c is None:
                c = conn()
            o = read(c)
        else:
            o = {"procs": pg_procs()}
        o["t"] = t
        fo.write(json.dumps(o, separators=(",", ":")) + "\n")
    except Exception as e:
        fo.write(json.dumps({"t": t, "err": str(e)}) + "\n")
        c = None
    fo.flush()
    time.sleep(max(0, 1 - (time.time() - t)))
