# HA-AA-001-S0 - how fast one core replays the log an 8-core primary writes

[measured] **H3 not refuted, indicative only: analysis and redo replay C02's log at 167 MB/s where the
primary wrote it at 12.9 MB/s, 13.0 times as fast**; 2.9 times with a pool of
64 MiB. One run a cell, on a drive reading about a third of its rested rate;
a `DEV-ASIS` figure decides nothing (`bench/README.md`).

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-ha-aa-001-a-warm-standby.md`, S0: H3 |
| Build | `v3.7.8-53-ge28aad680`, `Release`, `KDS_WAL_SEGMENT_POOL=ON`; server sha256 `e2cecd6274fd8c48...`, driver `f484ae94e3f10eb5...` |
| Method | **`DEV-ASIS`**: the host's NVMe as it stood. CLA's choice under the auto gate, on when the run was made (runner run 1798403517820), not the operator's |
| Device probe | 4,382 syncs/s after 90 s idle; 13,386 syncs/s before the smoke run |
| Host | Intel Core Ultra 7 270K Plus; the server on CPUs 0-7, the driver on CPUs 8-11; data, log and archive on one drive, xfs over `/dev/mapper/fedora-root` |
| Shape | the perf archive's C02: 1 warehouse, 16 terminals, templates `only-dlw`; `cores = 8`, `buffer_pool_frames = 131072`, `durability = group`, `checkpoint_spread_percent = 90`, `disk_queue = ring`, `archive_dir` set |
| Window | 2026-12-27 20:38:15 to 20:50:39 UTC (2026-12-28 05:38 to 05:50 (KST)), under `mlock measure`, which did not wait; load average 0.49, 0 competing builds |
| Raw | `archive/ha-aa-001-s0/`: `run.json`, `smoke.json`, `checks.json`, `run.log`, `sha256`; the driver is `tools/ha_aa_001_s0.py`, tidied after the run (an import moved, two unused lines cut); no hash of it as run was kept |

**Cut to fit 25 minutes**: C02's 120 s ramp-up and 600 s window are 30 s and
180 s, and each cell runs once. No throughput or latency of the primary was
kept: the driver is killed with the server, before it writes its report. No
waits were collected.

## 1. The primary

| | |
|---|---|
| Log written in the window | 2,320,633,144 bytes in 180.0 s: 12.9 MB/s |
| A 64 MiB segment filled in | 5.2 s; 35 rolls |
| Archive | 47 segments; 1 segment behind at both ends of the window; 0 failures |
| Backup (path B) before the load | 2.08 s |
| `kill -9`, then a mount | 5.34 s to the first answer: analysis 0.38 s, redo 0.96 s, 0 losers |

## 2. The replay

Each restore reads the same 2,707,021,048 bytes from the backup's start to the
archive's end: 19,130,024 records, 23,947,749 page applications, 3 losers, 0
compensations. Restores used the backup and archive with `--restore-target
latest --restore-only`.

| cell | pool | whole restore | analysis | redo | undo | outside the three |
|---|---|---|---|---|---|---|
| warm | 131,072 frames | 93.1 s | 5.33 s | 10.88 s | 1.42 s | 75.5 s |
| cold (backup and archive evicted before the restore copies them) | 131,072 frames | 105.4 s | 5.88 s | 10.56 s | 1.38 s | 87.5 s |
| small | 8,192 frames | 179.5 s | 6.03 s | 67.33 s | 3.90 s | 102.3 s |

| cell | redo | against the primary | analysis and redo | against the primary |
|---|---|---|---|---|
| warm | 249 MB/s | 19.3 x | 167 MB/s | 13.0 x |
| cold | 256 MB/s | 19.9 x | 165 MB/s | 12.8 x |
| small | 40.2 MB/s | 3.1 x | 36.9 MB/s | 2.9 x |

The driver's 4 consistency checks passed on the warm restore.

## 3. What it says of the engine, and what it does not

- **The pool's size moved the replay most**: a pool a sixteenth the size made redo
  6.2 times as long. The cold cell is no test of a cold log: a restore copies the
  archive first, and redo reads the fresh copies.
- **A restore's length is mostly not replay**: 81 % of the warm restore is
  outside analysis, redo and undo. It was not broken down.
- **Undo's 1.4 to 3.9 s with no compensation written is not explained** (census §4).
- The ratio is against a primary that a slow drive, shared with its archive,
  may have held back. An 8 s window of the smoke run, on the drive when it
  probed 13,386 syncs/s, wrote 15.6 MB/s.
- This engine has no earlier replay figure to compare with; none was found in
  the perf archive at `1edfe08` (a text search of `reports/`).
