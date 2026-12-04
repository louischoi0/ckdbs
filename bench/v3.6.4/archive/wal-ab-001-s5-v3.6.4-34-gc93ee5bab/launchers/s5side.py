#!/usr/bin/env python3
"""s5side.py <cell-dir> <port> <stop-file> <tools-dir> <warm: 0|1> <device>

WAL-AB-001-S5's reader beside one cell (plan.md beside this file). It runs
on the harness's CPUs, never the server's, and writes <cell-dir>.side.jsonl,
one line a second:

- "pool": `sys.meta`'s `wal_pool_*`, `wal_roll_body_*`, `wal_first_segment`
  and `wal_segments_removed`, read from a session on core 0 (the block is
  printed there only): sessions are opened until one reads `core` 0, and
  "pool_core" says which core answered (null until one did);
- "files": every file of the cell's wal_dir as [name, inode, size bytes,
  bytes in the page cache] (`fincore`);
- "disk": the device's reads completed, sectors read and ms reading
  (/proc/diskstats fields 4, 6, 7), as read.

With warm = 1 it is also S5's warm arm, over the pool's bodies and the two
highest-numbered segments only (the one being written and the one made
ready behind it): five times a second each is asked into the page cache
(posix_fadvise WILLNEED over the whole file), and once a second each the
line found short of its size in the cache is read whole. A segment behind
those is left to the kernel, as in the other arms. "warmed" counts the
files asked for since the last line and "reread" the files read whole at
this one ("files" is the reading before that read).
"vm": the kernel's reclaim counts (pages) and the host's memory (kB).
"""
import json, os, re, subprocess, sys, time

cell, port, stop, tools, warm, dev = sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4], sys.argv[5] == "1", sys.argv[6]
sys.path.insert(0, tools)
import ckdbs_cli  # noqa: E402

wal = cell + "/data/kds.db.wal"
KEEP = ("wal_pool_", "wal_roll_body_", "wal_first_segment", "wal_segments_removed", "core")
conn, tries = None, 0


def meta(c):
    rows, _ = c.rows("SELECT * FROM sys.meta")
    return {r[1]: r[2] for r in rows if r[1].startswith(KEEP)}


def pool():
    """One attempt a call at a session on core 0; then that session's reading."""
    global conn, tries
    try:
        if conn is None:
            if tries >= 200:
                return None
            tries += 1
            c = ckdbs_cli.ServerConnection("127.0.0.1", port, timeout=5.0)
            m = meta(c)
            if m.get("core") != "0":
                c.close()
                return None
            conn = c
            return m
        return meta(conn)
    except Exception:
        conn = None
        return None


def files():
    try:
        names = sorted(os.listdir(wal))
    except OSError:
        return []
    paths = [wal + "/" + n for n in names]
    if not paths:
        return []
    out = subprocess.run(["fincore", "--bytes", "--noheadings", "--raw", "-o", "RES,SIZE,FILE"] + paths,
                         capture_output=True, text=True).stdout
    o = []
    for line in out.splitlines():
        res, size, path = line.split(None, 2)
        try:
            ino = os.stat(path).st_ino
        except OSError:
            ino = None
        o.append([os.path.basename(path), ino, int(size), int(res)])
    return o


def disk():
    for line in open("/proc/diskstats"):
        f = line.split()
        if f[2] == dev:
            return [int(f[3]), int(f[5]), int(f[6])]
    return None


VM = ("pgsteal_kswapd", "pgsteal_direct", "pgscan_kswapd", "pgscan_direct", "workingset_refault_file")
MI = ("MemFree", "Cached", "Dirty", "Writeback", "Active(file)", "Inactive(file)", "AnonPages")


def vm():
    """The kernel's reclaim counts (pages) and the host's memory (kB), as read."""
    o = {}
    for line in open("/proc/vmstat"):
        k, v = line.split()
        if k in VM:
            o[k] = int(v)
    for line in open("/proc/meminfo"):
        k, v = line.split(":")
        if k in MI:
            o[k] = int(v.split()[0])
    return o


def read_in(path):
    """A whole read of one file: its pages are in the cache when it returns."""
    try:
        fd = os.open(path, os.O_RDONLY)
    except OSError:
        return
    try:
        at = 0
        while True:
            b = os.pread(fd, 1 << 20, at)
            if not b:
                break
            at += len(b)
    except OSError:
        pass
    finally:
        os.close(fd)


def targets(names):
    """The warm arm's files: every pool body, and the two highest-numbered
    segments (the one being written and the one made ready behind it)."""
    segs = []
    for n in names:
        m = re.fullmatch(r"wal-\d+-(\d+)\.log", n)
        if m:
            segs.append((int(m.group(1)), n))
    return [n for n in names if n.endswith(".body")] + [n for _, n in sorted(segs)[-2:]]


def warm_all():
    n = 0
    try:
        names = targets(os.listdir(wal))
    except OSError:
        return 0
    for name in names:
        try:
            fd = os.open(wal + "/" + name, os.O_RDONLY)
        except OSError:
            continue
        try:
            os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_WILLNEED)
            n += 1
        except OSError:
            pass
        finally:
            os.close(fd)
    return n


fo = open(cell + ".side.jsonl", "a")
warmed, last = 0, 0.0
while not os.path.exists(stop):
    t = time.time()
    if warm:
        warmed += warm_all()
    if t - last >= 1.0:
        last = t
        m = pool()
        fl = files()
        reread = 0
        if warm:
            # What the advice did not bring in is read in whole, once a second.
            want = set(targets([f[0] for f in fl]))
            for name, _, size, res in fl:
                if name in want and res < size:
                    read_in(wal + "/" + name)
                    reread += 1
        fo.write(json.dumps({"t": t, "pool_core": None if m is None else m.get("core"), "pool": m, "tries": tries,
                             "files": fl, "disk": disk(), "vm": vm(), "warmed": warmed, "reread": reread},
                            separators=(",", ":")) + "\n")
        fo.flush()
        warmed = 0
    time.sleep(max(0.0, 0.2 - (time.time() - t)))
