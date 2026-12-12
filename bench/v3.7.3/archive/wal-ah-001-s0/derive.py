#!/usr/bin/env python3
"""WAL-AH-001-S0: re-derive the order's section 1.2 from the perf archive.

Usage: python3 -I derive.py <path to db-perf-archive>

Reads, and writes nothing: for each of the four cases the order names, rep 1's
`raw/1/collect.json` and `raw/1/engine.log`. Standard library only.

What each figure is:
  log written     KDS: `wal_append_lsn` in `engine_end.meta` less the same in
                  `engine_start.meta` (an LSN is a byte position in the stream,
                  segment headers and roll padding included).
                  PostgreSQL: `wal.wal_bytes`, end less start.
  checkpoints     KDS: `checkpoints_recorded`, end less start, and beside it
                  the `[checkpoint] run:` lines of the engine log inside the
                  window. PostgreSQL: `checkpointer.num_timed` and
                  `num_requested`, end less start.
  log held (KDS)  `checkpoint_log_since_mark` (the log since the oldest core's
                  mark) at both ends; and, from the engine log's
                  `anchor published` lines, the log above the fold of every
                  core's latest `redo_start` at each publish inside the window
                  (the fold never goes down), with the segments it spans.
                  This is the log the recycler must keep, not a listing of the
                  directory: no raw file lists the directory.
  log held (PG)   the `checkpoint complete` lines inside the window:
                  `distance`, `lsn` less `redo lsn`, and the WAL files
                  removed and recycled (16 MiB each).
"""

import datetime
import json
import os
import re
import statistics
import sys

MIB = 1024 * 1024
GIB = 1024 * MIB
KDS_SEGMENT = 64 * MIB  # wal::kDefaultSegmentSize, include/kds/wal/log_device.hpp:129

CASES = [
    ("KDS C01", "kds", "cases/DBC01-KDS-v3.7.0-AA/r1/raw/1", (12.1, 40, 303, 20.2)),
    ("KDS C02", "kds", "cases/DBC02-KDS-v3.7.0-AA/r1/raw/1", (11.6, 40, 297, 19.8)),
    ("PGS C01 AA", "pgs", "cases/DBC01-PGS-17.12-AA/r1/raw/1", (37.7, 72, 523, 62.8)),
    ("PGS C02 AD", "pgs", "cases/DBC02-PGS-17.12-AD/r3/raw/1", (11.9, 24, 496, 19.8)),
]


def meta(rows):
    return {row[1]: row[2] for row in rows}


def spread(values):
    if not values:
        return "none"
    return "min %.0f / median %.0f / max %.0f" % (
        min(values), statistics.median(values), max(values))


def kds_log(path, start_s, end_s):
    """Runs and anchors of the engine log; the window is [start_s, end_s]."""
    runs = 0
    latest = {}          # core -> its latest published redo_start
    fold = 0
    held, segments, gaps = [], [], []
    last_begin = None
    last_durable = 0
    anchor = re.compile(r"anchor published: core=(\d+) checkpoint_lsn=(\d+) "
                        r"redo_start=(\d+) durable_lsn=(\d+)")
    with open(path, encoding="utf-8", errors="replace") as log:
        for line in log:
            stamp = line.split(" ", 1)[0]
            if not stamp.isdigit():
                continue
            inside = start_s <= int(stamp) <= end_s
            if "[checkpoint] run:" in line:
                runs += inside
                continue
            m = anchor.search(line)
            if not m:
                continue
            core, begin, redo, durable = (int(g) for g in m.groups())
            if durable < last_durable:
                # The log went back: another volume's history, not a restart
                # of this one (a restart's anchors continue the stream).
                latest, fold, last_begin = {}, 0, None
            last_durable = durable
            latest[core] = redo
            fold = max(fold, min(latest.values()))
            if inside:
                held.append((durable - fold) / MIB)
                segments.append(durable // KDS_SEGMENT - fold // KDS_SEGMENT + 1)
                if last_begin is not None:
                    gaps.append((begin - last_begin) / MIB)
            last_begin = begin
    return runs, held, segments, gaps


def pgs_log(path, start_s, end_s):
    distance, span, files = [], [], []
    done = re.compile(r"^(\d{4}-\d\d-\d\d \d\d:\d\d:\d\d)\.\d+ UTC .*checkpoint complete: .*"
                      r"(\d+) removed, (\d+) recycled; .*distance=(\d+) kB.*"
                      r"; lsn=([0-9A-F]+)/([0-9A-F]+), redo lsn=([0-9A-F]+)/([0-9A-F]+)")
    with open(path, encoding="utf-8", errors="replace") as log:
        for line in log:
            m = done.match(line)
            if not m:
                continue
            at = datetime.datetime.strptime(m.group(1), "%Y-%m-%d %H:%M:%S").replace(
                tzinfo=datetime.timezone.utc).timestamp()
            if not start_s <= at <= end_s:
                continue
            distance.append(int(m.group(4)) / 1024)
            lsn = (int(m.group(5), 16) << 32) + int(m.group(6), 16)
            redo = (int(m.group(7), 16) << 32) + int(m.group(8), 16)
            span.append((lsn - redo) / MIB)
            files.append(int(m.group(2)) + int(m.group(3)))
    return distance, span, files


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    archive = sys.argv[1]
    print("| case | window s | log written MiB | GiB | order's GiB | checkpoints | order's | "
          "MiB a checkpoint | order's | MiB a second | order's |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    notes = []
    for name, engine, rel, (o_gib, o_runs, o_each, o_rate) in CASES:
        raw = os.path.join(archive, rel)
        with open(os.path.join(raw, "collect.json"), encoding="utf-8") as f:
            collect = json.load(f)
        start_ns, end_ns = collect["window_ns"]
        window = (end_ns - start_ns) / 1e9
        start_s, end_s = start_ns / 1e9, end_ns / 1e9
        log_path = os.path.join(raw, "engine.log")
        if engine == "kds":
            a, b = meta(collect["engine_start"]["meta"]), meta(collect["engine_end"]["meta"])
            written = int(b["wal_append_lsn"]) - int(a["wal_append_lsn"])
            recorded = int(b["checkpoints_recorded"]) - int(a["checkpoints_recorded"])
            runs, held, segments, gaps = kds_log(log_path, start_s, end_s)
            count = recorded
            shown = "%d recorded, %d run lines" % (recorded, runs)
            notes.append(
                "%s: checkpoint_log_since_mark %.0f MiB at the start, %.0f MiB at the end; "
                "wal_pool_held %s -> %s, wal_pool_built +%d, wal_pool_overflow +%d, "
                "wal_rolls +%d; idle skipped +%d" % (
                    name, int(a["checkpoint_log_since_mark"]) / MIB,
                    int(b["checkpoint_log_since_mark"]) / MIB,
                    a["wal_pool_held"], b["wal_pool_held"],
                    int(b["wal_pool_built"]) - int(a["wal_pool_built"]),
                    int(b["wal_pool_overflow"]) - int(a["wal_pool_overflow"]),
                    int(b["wal_rolls"]) - int(a["wal_rolls"]),
                    int(b["checkpoints_idle_skipped"]) - int(a["checkpoints_idle_skipped"])))
            notes.append("%s: log above the fold's redo start at a publish, MiB: %s (%d publishes)"
                         % (name, spread(held), len(held)))
            notes.append("%s: segments that log spans: %s" % (name, spread(segments)))
            notes.append("%s: log between two runs' begin records, MiB: %s" % (name, spread(gaps)))
        else:
            a, b = collect["engine_start"], collect["engine_end"]
            written = b["wal"]["wal_bytes"] - a["wal"]["wal_bytes"]
            timed = b["checkpointer"]["num_timed"] - a["checkpointer"]["num_timed"]
            asked = b["checkpointer"]["num_requested"] - a["checkpointer"]["num_requested"]
            count = timed + asked
            shown = "%d timed, %d requested" % (timed, asked)
            distance, span, files = pgs_log(log_path, start_s, end_s)
            notes.append("%s: checkpoint complete lines in the window %d; distance MiB: %s"
                         % (name, len(distance), spread(distance)))
            notes.append("%s: lsn less redo lsn at completion, MiB: %s; "
                         "WAL files removed and recycled a checkpoint: %s"
                         % (name, spread(span), spread(files)))
        print("| %s | %.1f | %.0f | %.2f | %.1f | %s | %d | %.0f | %d | %.1f | %.1f |" % (
            name, window, written / MIB, written / GIB, o_gib, shown, o_runs,
            written / MIB / count if count else float("nan"), o_each,
            written / MIB / window, o_rate))
    print()
    for note in notes:
        print("- " + note)


if __name__ == "__main__":
    main()
