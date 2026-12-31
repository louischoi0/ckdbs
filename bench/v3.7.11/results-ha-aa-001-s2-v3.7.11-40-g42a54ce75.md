# HA-AA-001-S2 - what a segment sealed at an age costs the primary under C02

[measured] **H4 not refuted: at `wal_seal_interval_s = 60` C02 reads 4,997 tps
against 4,809 with the key off**, a mean of 3 cells each, and every cell of the
one but its best (5,629 tps) lies inside the other's 4,519 to 5,286. **At 60 s
the key sealed nothing there**: a segment fills in about 2.7 s, so what was
read is the tick and not a seal. **At 1 s, where it sealed 30 and 31 segments
in 55 s, C02 reads 2,960 tps, 38 % less.**

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-ha-aa-001-a-warm-standby.md`, S2: H4 |
| Build | `v3.7.11-40-g42a54ce75`, `Release`, `KDS_WAL_SEGMENT_POOL=ON`; server sha256 `3d9c8bb589e91ec5...`, driver `f484ae94e3f10eb5...`; one binary, the arms differ by the key |
| Method | **`DEV-GATED`**, CLA's choice under the auto gate (runner run 1798698831085), not the operator's: a cell starts after 90 s idle on a probe at or above 90 % of the rested one |
| Device probe | rested 11,816 syncs/s before the first run and 9,830 syncs/s before the second; admitting probes 12,574 to 13,169 syncs/s. Two cells read 8,599 and 6,355 syncs/s first and waited 90 s more |
| Host | Intel Core Ultra 7 270K Plus; the server on CPUs 0-7, the driver on CPUs 8-11; data, log and archive on one drive, xfs |
| Shape | the perf archive's C02: 1 warehouse, 16 terminals, templates `only-dlw`; `cores = 8`, `buffer_pool_frames = 131072`, `durability = group`, `checkpoint_spread_percent = 90`, `disk_queue = ring`, `archive_dir` set in every arm |
| Window | 10 s of ramp-up and 45 s measured a cell; 2026-12-31 06:56 to 07:09 and 07:11 to 07:27 UTC (15:56 to 16:27 (KST)), under `mlock measure`; load average 0.19 to 0.96 at each start |
| Raw | `archive/ha-aa-001-s2/`: `round0.json`, `round1.json`, `quiet.json`, `idle.txt`, `run.log`; the driver is `tools/ha_aa_001_s2.py` |

**What was cut and what went wrong.** C02's 120 s ramp-up and 600 s window are
10 s and 45 s, and an arm has 3 cells, 2 at 1 s. The first run stopped at its
fourth cell on the driver's own error (a wrong column of `sys.ash`); that cell
wrote no row, and the second run took the remaining cells in another order.
About 29 minutes of measuring, over the stage's 25. The driver keeps p50 and
p99 only: no p0 and no p25.

## 1. Throughput and latency

Cells in the order they ran within an arm; `w`, read under ASH at 10 Hz.

| arm | tps | mean | server CPU an operation | segments sealed for their age | longest roll hold |
|---|---|---|---|---|---|
| off | 5,286 / 4,624 / 4,519 `w` tps | 4,809 tps | 311 / 307 / 304 µs | 0 | 11.0 / 1.0 / 13.9 ms |
| 60 s | 4,757 / 5,629 / 4,607 `w` tps | 4,997 tps | 293 / 285 / 301 µs | 0 | 14.1 / 14.3 / 16.2 ms |
| 1 s | 2,897 / 3,023 `w` tps | 2,960 tps | 336 / 315 µs | 30 / 31 | 302.3 / 157.2 ms |

| p50, p99 | off | 60 s | 1 s |
|---|---|---|---|
| New-Order p50 | 1.02 / 1.08 / 1.07 ms | 1.07 / 1.01 / 1.06 ms | 1.07 / 1.07 ms |
| New-Order p99 | 17.1 / 22.3 / 18.3 ms | 21.9 / 17.0 / 26.0 ms | 35.2 / 26.4 ms |
| Payment p50 | 0.99 / 0.99 / 1.00 ms | 0.99 / 0.99 / 1.00 ms | 1.00 / 1.00 ms |
| Payment p99 | 16.4 / 21.2 / 18.2 ms | 20.7 / 16.6 / 23.6 ms | 28.9 / 24.4 ms |
| Order-Status p99 | 14.3 / 17.2 / 16.4 ms | 16.2 / 14.4 / 17.2 ms | 24.6 / 15.1 ms |
| Stock-Level p99 | 14.4 / 16.3 / 16.4 ms | 14.6 / 14.3 / 16.7 ms | 17.0 / 16.5 ms |
| Delivery p99 | 17.2 / 22.1 / 18.3 ms | 20.4 / 17.3 / 26.5 ms | 38.7 / 28.4 ms |

No transaction failed. **Three cells an arm, whose best is 17 %
(off) and 22 % (60 s) above their worst, resolve no difference smaller than
about that**: "not refuted" says that no
cost of that size is there, and the p99 of the last 60 s cell is the highest
of its six (New-Order 26.0 ms) with no seal made in it.

**The 1 s arm sealed once in about 1.8 s and not once a second**: a seal waits
for the archive to have taken the segment before, and the archiver looks once
a second when it has nothing to do.

## 2. Waits (last run)

The `w` cells: 10 Hz, the samples past the ramp-up, by class over all 8 cores.

| | off | 60 s | 1 s |
|---|---|---|---|
| samples | 7,389 | 7,537 | 7,693 |
| `commit.wal_flush` (Commit) | 85.6 % | 86.9 % | 90.2 % |
| `app.lock_wait` (Application) | 7.5 % | 6.9 % | 4.3 % |
| runnable (CPU) | 5.7 % | 4.9 % | 3.6 % |
| `sysio.wal_write` (System I/O) | 1.1 % | 1.3 % | 1.9 % |
| a `commit.wal_flush` wait, mean, `sys.wait_stats` since the mount | 2.86 ms | 2.76 ms | 4.85 ms |

The sampler shows no `ON_CPU`, and the writer and archiver threads are not
sampled. `sys.lock_waits`, `sys.wait_histogram` and the sampler's dropped
counts were not collected.

## 3. One commit on a server nobody else writes to

A check, not a measurement (`--only quiet`): one `INSERT` on an idle 8-core
server, `kill -9`, and a restore of an earlier backup through the archive to
`latest`.

| key | the commit's segment in the archive | the row after the restore |
|---|---|---|
| 2 s | 2.9 s after the commit | present |
| off | not within 6 s, when the server was killed | **absent** |

`idle.txt` follows a second server for 75 s, taken by a loop over `SHOW META`
that is not kept in the tree (columns: seconds, the event, `wal_append_lsn`, the
offset in its segment, `wal_archive_age_seals`): one seal for the mount's segment
and the `CREATE TABLE` each, one about 2 s after the `INSERT`, and none in the
minute after it, while the checkpoints of the cores wrote their records.

## 4. What it says of the engine

- **The key costs nothing that this run can read where the log fills its
  segments anyway**, which is where a primary has throughput to lose.
- **At an age near the time a segment takes to fill it is expensive**: commits
  waited 1.7 times as long for their sync. Each seal hands the archive 64 MiB
  whatever it holds: 37 MB/s here, on the drive the log syncs to, against 22 to
  27 MB/s in the other arms, for 40 % less work. That
  the archive's copy is the cause was not isolated from the rolls themselves,
  whose holds came to 0.4 to 0.7 s of 55 s. An archive on another device, as an
  operator would have it, was not measured.
- This engine has no earlier figure for the key. The perf archive was not
  searched again for this run: the key did not exist before this stage. Its
  C02 cells run without an archive and for longer, so no delta is taken.
