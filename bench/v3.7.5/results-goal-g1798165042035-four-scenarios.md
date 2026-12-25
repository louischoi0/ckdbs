# Goal run G1798165042035: C01 to C04 against PostgreSQL, and what the drive's slow flushes follow

(being written; the closing commit carries the conclusion)

## Stamp

| | |
|---|---|
| Date | 2026-12-25, 02:18 UTC on |
| Method | **`DEV-ASIS`**: a device probe a rep, 60 s rest between cells, no gate. Only a delta crossed inside one window is a finding |
| Cells | one rep a cell, 120 s ramp-up + 600 s; cells named T, F, L and TP are traced diagnostics (120 + 240 s) and are no finding |
| Host | Intel Core Ultra 7 270K Plus, Linux 7.3.10-300.fc45, CPU governor `powersave`, one NVMe under LVM and xfs. Two other `kds_server`s, an Oracle instance and the desktop were running; the block traces read their writes at 0.0 MB/s |
| Rig | a copy of `db-perf-archive`'s harness; configs `KDS-v3.7.0-JI` (C01, C02, C04), `KDS-v3.7.0-JN` (C03), `PGS-17.12-AD` |
| Not collected | ASH; p0 and p25. The waits are `sys.wait_stats` over the window |
| Raw | `~/bench-runs/g1798165042035/` (`cells.txt` names each cell's directory) |

| arm | source | sha256 |
|---|---|---|
| A | `fcfd9af48` | `7c968149...` |
| E | dev, `a8e7474bf` (`87e293e8a`'s source) | `f34c1ab1...` |
| B | dev + the sync gap ended at 32 KiB (rejected) | `d2d7ace1...` |
| D | dev + the eviction drain's writeback request | `7cc4e2d8...` |
| N | `0eee3837d`, the `CALL` path's CPU cuts | `8a3d295d...` |
| L | dev, link-time optimisation (rejected) | `94e192a9...` |

## The drive

Read from the block layer's tracepoints (`block_rq_issue`,
`block_rq_complete`, no privilege needed) and from lone-writer probes.

- A slow flush of 10 to 13 ms is one request in the drive, issue to
  complete. In the drive's slow mode one comes per 64 flushes or per 2 MiB
  or so written, whichever is first; in its fast mode nearly none does. The
  modes change by themselves.

| cell (30 s traced) | log flushes/s | slow ones/s | share of the time in slow flushes | in the rest | MiB written between two slow ones, p50 | log write p50 / p90 us |
|---|---|---|---|---|---|---|
| dev C01 | 462 | 22.9 | 26.3 % | 17.0 % | 2.14 | 29 / 37 |
| PostgreSQL C01 | 1,534 | 33.4 | 38.2 % | 25.8 % | 1.73 | 20 / 31 |
| dev C04 | 1,271 | 16.8 | 18.6 % | 18.0 % | 0.76 | 15 / 20 |

- The log's writes do not queue behind the page writes, so a priority for
  them has nothing to give.
