#!/usr/bin/env python3
"""VHEAP-AA-001-S5's copy of S3's probe, its slot counters added: the cells for H3, H4 and Q6: whether a relation's var-heap
chain stops growing, and how much of it is dead where it does.

  plateau.py --server <kds_server copy> --dir <new disk directory> [--cells a,b]

  whole-paced   every row's value assigned again, ten passes, 200 rows a
                statement; after each pass the driver is let finish
  whole-run     the same with no wait between passes
  random-run    one row at random a statement, ten times the relation's rows

`var-heap pages` is read from the data file after a SYNC (a page of type 10
owned by the relation), with each slot's length as its value bytes, live or
dead. In the `-run` cells a SYNC between passes would be a wait, so each
pass reads `pages_allocated` instead, whose only other growers are the undo
log and the tree's few leaves, and the file is read once at the end, twice:
at once, and after the driver has finished.
"""
import argparse
import os
import random
import re
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../tools"))
import kwp  # noqa: E402

KEYS = ("pages_allocated", "wal_append_lsn", "owed_values_pending", "owed_values_dropped",
        "owed_values_refused", "varheap_pages_pending", "varheap_pages_set_back",
        "varheap_pages_listed", "varheap_pages_lost", "varheap_pages_dropped",
        "varheap_slots_noted", "varheap_slots_filled", "varheap_slots_offered", "varheap_slots_pending",
        "varheap_slots_dropped", "varheap_slots_refused")
PAGE = 8192


class Server:
    def __init__(self, binary, directory, port, cores, checkpoint_ms):
        os.makedirs(directory)
        self.db = os.path.join(directory, "p.db")
        conf = os.path.join(directory, "kds.conf")
        with open(conf, "w") as f:
            f.write(f"port = {port}\nlisten_address = 127.0.0.1\n"
                    f"buffer_pool_frames = 131072\ncores = {cores}\n"
                    f"checkpoint_interval_ms = {checkpoint_ms}\n")
        out = open(os.path.join(directory, "server.out"), "a")
        self.p = subprocess.Popen([binary, self.db, "--config", conf, "--log-dir", directory],
                                  stdout=out, stderr=out)
        for _ in range(300):
            try:
                self.c = kwp.Connection("127.0.0.1", port, timeout=300)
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
            out[k] = int(m.group(1)) if m else 0
        return out

    def settle(self):
        begun = time.monotonic()
        for _ in range(4000):
            m = self.meta()
            if m["owed_values_pending"] == 0 and m["varheap_pages_pending"] == 0 and m["varheap_slots_pending"] == 0:
                return m, time.monotonic() - begun
            time.sleep(0.05)
        sys.exit(f"the driver did not finish: {m}")

    def scan(self):
        self.c.execute("SYNC")
        pages = live = dead = empty = 0
        with open(self.db, "rb") as f:
            while True:
                b = f.read(PAGE)
                if len(b) < PAGE:
                    break
                if b[0] != 10 or struct.unpack_from("<Q", b, 24)[0] != self.owner:
                    continue
                pages += 1
                n = struct.unpack_from("<H", b, 34)[0]
                at = sum(1 for i in range(n) if struct.unpack_from("<H", b, 40 + 4 * i)[0])
                empty += at == 0
                for i in range(n):
                    off, size = struct.unpack_from("<HH", b, 40 + 4 * i)
                    if off:
                        live += size
                    else:
                        dead += size
        return pages, live, dead, empty


def literal(rng, size):
    if isinstance(size, tuple):
        size = rng.randint(*size)
    return "'" + rng.randbytes(size).hex() + "'"


def report(label, s, scanned):
    pages, live, dead, empty = scanned
    print(f"{label}: {pages} var-heap pages, {live / 1e6:.2f} MB live, {dead / 1e6:.2f} MB dead:"
          f" {100 * dead / (live + dead):.1f} % of the value bytes; {empty} pages with no live value;"
          f" live is {100 * live / (pages * PAGE):.1f} % of the pages", flush=True)


def cell(s, kind, size, rows, rng):
    s.c.execute("CREATE TABLE t (id int64, v bytea) BTREE")
    fields, got, _, _ = s.c.execute("SELECT oid FROM sys.relation_stats WHERE name = 't'")
    s.owner = int(kwp.render_value(fields[0], got[0][0]))
    for at in range(1, rows + 1, 200):
        s.c.execute("INSERT INTO t VALUES " + ", ".join(
            f"({i}, {literal(rng, size)})" for i in range(at, min(at + 200, rows + 1))))
    tag = f"{kind} {size} B x {rows}"
    report(f"{tag} loaded", s, s.scan())
    loaded = s.meta()["pages_allocated"]
    begun = time.monotonic()
    for turn in range(1, 11):
        if kind == "random-run":
            for _ in range(rows):
                s.c.execute(f"UPDATE t SET v = {literal(rng, size)}"
                            f" WHERE id = {rng.randint(1, rows)}")
        else:
            for at in range(1, rows + 1, 200):
                # One value a statement: the rows' bytes differ between
                # statements, and no page's two values from each other.
                s.c.execute(f"UPDATE t SET v = {literal(rng, size)}"
                            f" WHERE id BETWEEN {at} AND {min(at + 199, rows)}")
        if kind == "whole-paced":
            _, waited = s.settle()
            report(f"{tag} pass {turn} (the driver's {waited:.2f} s)", s, s.scan())
            continue
        m = s.meta()
        print(f"{tag} turn {turn} at {time.monotonic() - begun:.1f} s: pages allocated since the"
              f" load {m['pages_allocated'] - loaded}; values pending {m['owed_values_pending']},"
              f" dropped {m['owed_values_dropped']}; pages pending {m['varheap_pages_pending']},"
              f" listed {m['varheap_pages_listed']}, set back {m['varheap_pages_set_back']}",
              flush=True)
    if kind != "whole-paced":
        report(f"{tag} at the end", s, s.scan())
        _, waited = s.settle()
        report(f"{tag} settled after {waited:.2f} s", s, s.scan())
    print(f"{tag} counters {s.meta()}", flush=True)


CELLS = {
    "paced-3072": ("whole-paced", 3072, 10000),
    "run-3072": ("whole-run", 3072, 10000),
    "run-200": ("whole-run", 200, 40000),
    "random-3072": ("random-run", 3072, 5000),
    "random-200": ("random-run", 200, 10000),
    "random-8000": ("random-run", 8000, 3000),
    # S5's: no two lengths alike but by chance, so few slots are filled.
    "vary-3072": ("random-run", (2048, 4096), 5000),
}


def main():
    a = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    a.add_argument("--server", required=True)
    a.add_argument("--dir", required=True)
    a.add_argument("--cells", default=",".join(CELLS))
    a.add_argument("--cores", type=int, default=1)
    a.add_argument("--checkpoint-ms", type=int, default=15000)
    a.add_argument("--port", type=int, default=25493)
    a = a.parse_args()
    print(time.strftime("%Y-%m-%d %H:%M:%S UTC", time.gmtime()), "cores", a.cores,
          "checkpoint_interval_ms", a.checkpoint_ms)
    print("loadavg", open("/proc/loadavg").read().strip())
    for name in a.cells.split(","):
        kind, size, rows = CELLS[name]
        s = Server(a.server, os.path.join(a.dir, name), a.port, a.cores,
                   a.checkpoint_ms)
        try:
            cell(s, kind, size, rows, random.Random(20261231))
        finally:
            s.stop()


if __name__ == "__main__":
    main()
