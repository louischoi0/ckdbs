#!/usr/bin/env python3
"""VHEAP-AA-001-S0's probe for H5: what releasing a spilled value costs, read
off the retire of a deleted row, which releases one today.

  release_cost.py --server <kds_server copy> --dir <new disk directory>

Two relations of the same rows a cell, one whose `bytea` spills (random
bytes) and one whose value stays in the row. Every row is deleted in one
statement. The log and the images are read from before that statement to the
driver's last note struck and the log still for 0.3 s; the spilled relation's
less the inline one's is the releases (the DELETE itself writes no var-heap
page). Misses and CPU are read from the statement's reply on, since a DELETE
decodes its rows whole and so reads every spilled value itself: a cell whose
retire began before the reply reads low there, and says so. One core, no
checkpoint cadence, so nothing else writes. States, before the DELETE:

  created  just loaded: no var-heap page owes an image
  written  after SYNC: every page owes one (docs/spec/wal.md section 10)
  evicted  after SYNC and a restart into a pool of 384 frames, the floor and under half
           the 1,000 var-heap pages: the release reads its page again

The `update` rows are the price beside it: the log one UPDATE of every
spilled value writes, today, whose replaced values nothing releases.
"""
import argparse
import os
import random
import re
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
import kwp  # noqa: E402

CELLS = ((200, 8000), (3072, 2000), (8000, 1000))
KEYS = ("wal_append_lsn", "wal_image_records", "wal_image_bytes", "wal_packed_image_records",
        "wal_packed_image_bytes", "pool_misses", "retire_notes_pending", "retire_notes_dropped")


class Server:
    def __init__(self, binary, directory, port):
        self.binary, self.dir, self.port = binary, directory, port
        os.makedirs(directory)
        self.conf = os.path.join(directory, "kds.conf")
        self.start()

    def start(self, frames=65536):
        with open(self.conf, "w") as f:
            f.write(f"port = {self.port}\nlisten_address = 127.0.0.1\n"
                    f"buffer_pool_frames = {frames}\ncores = 1\ncheckpoint_interval_ms = 0\n")
        out = open(os.path.join(self.dir, "server.out"), "a")
        self.p = subprocess.Popen([self.binary, os.path.join(self.dir, "p.db"), "--config",
                                   self.conf, "--log-dir", self.dir], stdout=out, stderr=out)
        for _ in range(300):
            try:
                self.c = kwp.Connection("127.0.0.1", self.port, timeout=300)
                return
            except OSError:
                if self.p.poll() is not None:
                    sys.exit("the server stopped; see " + out.name)
                time.sleep(0.1)
        sys.exit("the server did not answer")

    def stop(self):
        self.p.terminate()
        self.p.wait(timeout=120)

    def meta(self):
        fields, rows, _, _ = self.c.execute("SHOW META")
        text = " ".join(kwp.render_value(f, r) or "" for row in rows for f, r in zip(fields, row))
        out = {}
        for k in KEYS:
            m = re.search(rf"\b{k}\D+(\d+)", text)
            if m is None:
                sys.exit(f"no {k} in SHOW META")
            out[k] = int(m.group(1))
        tasks = f"/proc/{self.p.pid}/task"
        out["cpu_ns"] = sum(int(open(f"{tasks}/{t}/schedstat").read().split()[0])
                            for t in os.listdir(tasks))
        return out

    def settled(self):
        still, last = 0, None
        for _ in range(6000):
            m = self.meta()
            quiet = m["retire_notes_pending"] == 0 and m["wal_append_lsn"] == last
            still = still + 1 if quiet else 0
            if still >= 6:
                return m
            last = m["wal_append_lsn"]
            time.sleep(0.05)
        sys.exit("the retire did not settle")


def delta(a, b):
    return {k: b[k] - a[k] for k in a}


def load(s, name, size, rows, rng):
    s.c.execute(f"CREATE TABLE {name} (id int64, v bytea) BTREE")
    left = rows
    while left:
        k = min(left, 200)
        s.c.execute(f"INSERT INTO {name} VALUES " +
                    ", ".join(f"('{rng.randbytes(size).hex()}')" for _ in range(k)))
        left -= k


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--server", required=True)
    a.add_argument("--dir", required=True)
    a.add_argument("--port", type=int, default=25491)
    a = a.parse_args()
    print(time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime()))
    print("loadavg", open("/proc/loadavg").read().strip())
    rng = random.Random(20261231)
    for state in ("created", "written", "evicted"):
        for size, rows in CELLS:
            if state == "evicted" and size == 200:
                continue  # its 206 pages fit the small pool
            s = Server(a.server, os.path.join(a.dir, f"{state}-{size}"), a.port)
            try:
                load(s, "spilled", size, rows, rng)
                load(s, "inline_", 8, rows, rng)
                if state != "created":
                    s.c.execute("SYNC")
                got = {}
                for name in ("inline_", "spilled"):
                    if state == "evicted":
                        s.stop()
                        s.start(frames=384)
                    before = s.settled()
                    s.c.execute(f"DELETE FROM {name} WHERE id >= 1")
                    mid = s.meta()
                    end = s.settled()
                    got[name] = (delta(before, end), delta(mid, end))
                (whole, after), (i_whole, i_after) = got["spilled"], got["inline_"]
                d, late = delta(i_whole, whole), delta(i_after, after)
                pages = -(-rows // (8148 // (size + 4)))
                images = d["wal_image_records"] + d["wal_packed_image_records"]
                image_bytes = d["wal_image_bytes"] + d["wal_packed_image_bytes"]
                early = after["wal_append_lsn"] < d["wal_append_lsn"]
                print(f"release {state:8s}{size:5d} B x {rows}: {pages} var-heap pages;"
                      f" log {d['wal_append_lsn'] / rows:.1f} B a value: {images} images,"
                      f" {image_bytes / rows:.1f} B, and {(d['wal_append_lsn'] - image_bytes) / rows:.1f} B;"
                      f" after the reply: misses {late['pool_misses']}, CPU {late['cpu_ns'] / 1000 / rows:.2f}"
                      f" us a value{' (began before the reply)' if early else ''};"
                      f" the inline row's DELETE and retire {i_whole['wal_append_lsn'] / rows:.1f} B;"
                      f" notes dropped {whole['retire_notes_dropped']}", flush=True)
                if state == "created":
                    load(s, "up", size, rows, rng)
                    before = s.settled()
                    s.c.execute(f"UPDATE up SET v = '{rng.randbytes(size).hex()}' WHERE id >= 1")
                    u = delta(before, s.settled())
                    print(f"update  created {size:5d} B x {rows}: log {u['wal_append_lsn'] / rows:8.1f} B"
                          f" a value, {u['wal_append_lsn'] / rows / size:.2f} x its bytes", flush=True)
            finally:
                s.stop()


if __name__ == "__main__":
    main()
