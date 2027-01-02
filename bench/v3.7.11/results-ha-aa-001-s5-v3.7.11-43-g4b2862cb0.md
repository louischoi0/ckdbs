# HA-AA-001-S5 - what the milestone costs a primary under C02, opening commit against closing commit

[measured] **No cost is read, and none smaller than the cells' own spread is
excluded.** With the archive off C02 reads 6,785 tps at the opening commit and
6,845 tps at the closing one (+0.9 %); with it on, 5,195 and 4,996 tps (-3.8 %),
the closing commit below in both rounds. Two cells an arm: the closing commit's
two cells without the archive are 32 % apart, and S2's three cells of one binary
with the archive on were 17 % apart. **The -3.8 % is not settled by this run.**

## Stamp

| | |
|---|---|
| Work order | `instructions/v3.7.0/workorder-ha-aa-001-a-warm-standby.md`, S5: the overhead A/B |
| Builds | opening `12aa20ea7` (`v3.7.11-38-g12aa20ea7`, the commit S1's code was cut from), server sha256 `68eddeaea05cf6a9...`; closing `4b2862cb0` (`v3.7.11-43-g4b2862cb0`), sha256 `a94734760e4d4591...`, built at `2d08a172e`, whose build inputs are the same. Both `Release`, `KDS_WAL_SEGMENT_POOL=ON`, `KDS_WITH_TLS=ON`, the same compiler. Driver `f484ae94e3f10eb5...` |
| Method | **`DEV-GATED`**, CLA's choice under the auto gate (runner run 1798709258348), not the operator's, as S2 and S4: a cell starts after 90 s idle on a probe at or above 90 % of the rested one |
| Device probe | rested 13,173 syncs/s; admitting probes 12,884 to 13,130 syncs/s. Two cells read 5,586 and 7,662 syncs/s first and waited 90 s more |
| Host | Intel Core Ultra 7 270K Plus; the server on CPUs 0-7, the driver on 8-11; data, log and archive on one NVMe drive, xfs |
| Shape | the perf archive's C02 (1 warehouse, 16 terminals, `only-dlw`); `cores = 8`, `buffer_pool_frames = 131072`, `durability = group`, `checkpoint_spread_percent = 90`, `disk_queue = ring`; `wal_seal_interval_s` unset in every arm |
| Order | opening off, closing off, closing on, opening on; then closing off, opening off, opening on, closing on, read under ASH at 10 Hz |
| Window | 10 s of ramp-up and 45 s measured a cell; 2026-12-31 18:29 to 18:54 (KST), under `mlock measure`; no wait for the lock; load average 0.56 to 0.86 at each start, no build running |
| Raw | `archive/ha-aa-001-s5/`: `run.json`, `run.log`; `procedures.txt` (§4). The driver is `tools/ha_aa_001_close.py` |

**What was cut.** C02's 120 s and 600 s are 10 s and 45 s, and an arm has two
cells: the stage's 25 minutes hold eight. The driver keeps p50 and p99 only, so no
p0 and no p25. The perf archive holds no case of either commit. The driver was
corrected after the run in what a failing cell leaves behind and in what its
report prints; no figure here moved.

## 1. Throughput and server CPU

| | opening, off | closing, off | opening, archive on | closing, archive on |
|---|---|---|---|---|
| tps, round 1 / round 2 | 7,080 / 6,490 tps | 7,796 / 5,893 tps | 5,201 / 5,188 tps | 5,149 / 4,843 tps |
| mean | 6,785 tps | 6,845 tps | 5,195 tps | 4,996 tps |
| server CPU an operation (a diagnostic) | 290 / 277 µs | 267 / 285 µs | 311 / 297 µs | 307 / 288 µs |
| segments rolled | 29 / 25 | 29 / 23 | 22 / 21 | 22 / 19 |
| failed | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 |

## 2. Latency

| p50, p99 | opening, off | closing, off | opening, archive on | closing, archive on |
|---|---|---|---|---|
| New-Order p50 | 1.01 / 1.02 ms | 1.00 / 1.04 ms | 1.01 / 1.02 ms | 1.02 / 1.03 ms |
| New-Order p99 | 15.2 / 21.7 ms | 14.0 / 21.2 ms | 18.2 / 17.6 ms | 17.5 / 18.2 ms |
| Payment p50 | 0.99 / 0.99 ms | 0.98 / 0.99 ms | 0.99 / 0.99 ms | 0.99 / 0.99 ms |
| Payment p99 | 15.1 / 20.7 ms | 13.7 / 18.9 ms | 17.7 / 16.9 ms | 17.4 / 17.2 ms |
| Order-Status p99 | 13.7 / 14.4 ms | 12.3 / 16.1 ms | 14.5 / 14.4 ms | 14.7 / 14.7 ms |
| Stock-Level p99 | 13.5 / 14.2 ms | 12.0 / 14.7 ms | 14.5 / 14.4 ms | 14.8 / 14.5 ms |
| Delivery p99 | 15.1 / 21.4 ms | 14.1 / 21.7 ms | 19.4 / 16.9 ms | 17.7 / 18.2 ms |

## Waits (last run)

Round 2, 10 Hz, the samples past the ramp-up, over 8 cores.

| | opening, off | closing, off | opening, archive on | closing, archive on |
|---|---|---|---|---|
| samples | 7,174 | 7,277 | 7,285 | 7,436 |
| `commit.wal_flush` (Commit) | 82.3 % | 82.9 % | 84.6 % | 85.8 % |
| `app.lock_wait` (Application) | 10.1 % | 9.3 % | 8.7 % | 7.6 % |
| runnable (CPU) | 7.2 % | 7.2 % | 5.7 % | 5.2 % |
| `sysio.wal_write` (System I/O) | 0.4 % | 0.5 % | 0.9 % | 1.2 % |
| a `commit.wal_flush` wait, mean, `sys.wait_stats` since the mount | 1.85 ms | 2.05 ms | 2.33 ms | 2.73 ms |

The sampler shows no `ON_CPU`, and the writer and archiver threads are not
sampled. `sys.lock_waits` and `sys.wait_histogram` were not collected.

## 3. What it says of the engine

- **The closing commit's lower throughput with the archive on goes with a longer
  flush** (2.73 against 2.33 ms) and no more server CPU. What the milestone changed
  on a primary's path was read again for it: with `wal_seal_interval_s` unset
  no tick is armed, an append takes the same branches, and the archiver's loop
  is unchanged. So no cause is known in the code, and the drive, which the log
  and the archive share, is the likelier one (Estimate, confidence: medium). More
  pairs would settle it; the budget held none.
- **The archive itself costs C02 23 % at the opening commit and 27 % at the
  closing one**, on the log's own drive. An operator puts it elsewhere; that was
  not measured.

## 4. The manual's procedures, run once

`procedures.txt`, a check and no measurement, on 2-core servers with a 2 s
interval: every refusal `manual/server/standby.md` quotes there, the planned
switchover (3 of 3 rows on the promoted server), and a failover whose archive had
refused since the backup: the dead primary's `wal-0-2.log`, copied into the
archive, brought row 2 back; its unsealed `wal-0-3.log` halted the standby by name
and was taken out, and row 3, whose commit lay there, was lost, as section 5 says.
`wal_archive_next_segment` passed the switchover's quotient 2.8 s after a commit.
