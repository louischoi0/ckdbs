# WAL-AB-001-S5: the plan, written before any cell of the pass ran

Written 2026-12-03 by CLA on `wal-ab-001-s2-wip`, after S4's results file
and its review, and after two smoke cells of this stage's reader (29 s and
31 s, 8 s windows, kept under `smoke/`; not measurements). The order's S5:
"the wait-out under the pool: its share of a commit's wait by cell, and
what bounds the rate where the spans fell and the rate did not. H6
answered; a stop for Q6."

## What S4 and the smokes leave to this pass

- S4: with the pool on, the log's own write (`flush_write`) is 17 to
  141 µs on the mean against about 1 µs, in runs of seconds that start at
  a roll, and the reactors spin it out (KG-511). S4 inferred, and did not
  measure, that a body the pool hands over is out of the page cache, so
  each first write into one of its pages reads the page first.
- The second smoke, measured: in a 30 s cell the kernel's `kswapd` took
  688,786 file pages (2.7 GiB) with 14.4 GiB of the host's memory free,
  and segment files written ten seconds earlier read 1 to 47 MiB of 64 in
  the cache. No call in the engine drops a page (`src/`, `include/`: no
  `fadvise`, `madvise`, `sync_file_range`, `O_DIRECT`), no cgroup above
  the server sets a memory limit, and a 64 MiB file written and synced
  beside the cells, idle, kept every page for 15 s. Why `kswapd` runs with
  that much free is not established.
- S4 could not read the pool's counts: `sys.meta` prints them on core 0
  only. This pass's reader opens sessions until one is on core 0.

## Arms

- **A**: the order's opening commit, `1c4edbfe8` (S4's `bin-a`).
- **B**: `c93ee5bab` with `-DKDS_WAL_SEGMENT_POOL=ON` (S4's `bin-b`).
- **W**: B's binary, and beside it `s5side.py` keeping the pool's bodies
  and the two highest-numbered segments in the page cache (asked for with
  `POSIX_FADV_WILLNEED` five times a second; read whole once a second
  where `fincore` finds one short). **W is a rig's arm, not a build**: it
  shows what a pooled body costs when it is cached, by an outside reader
  on the harness's CPUs whose own reads reach the device.

The binaries are S4's copies, unmoved (`../s4/binaries-sha256.txt`).

## The cell and the grid

GE's cell, unmodified, as S4: scenario 5, `group`, 32 terminals, 8
warehouses, a 30 s window, the server on CPUs `0..cores-1`, the harness
and every reader on 16-23, `ash_interval_ms = 100` in every cell. Beside
every cell, every arm: `devsample.py`, and `s5side.py`'s 1 Hz line (the
pool's counts from core 0; each wal_dir file's bytes in the page cache;
the device's reads; the kernel's reclaim counts and the host's memory).

| group | cores | cells, in order |
|---|---|---|
| r1c4 | 4 | `r1c4-a1` A, `r1c4-b` B, `r1c4-w` W, `r1c4-a2` A |
| r1c8 | 8 | `r1c8-a1` A, `r1c8-b` B, `r1c8-w` W, `r1c8-a2` A |
| r2c4 | 4 | `r2c4-a1` A, `r2c4-w` W, `r2c4-b` B, `r2c4-a2` A |
| r2c8 | 8 | `r2c8-a1` A, `r2c8-w` W, `r2c8-b` B, `r2c8-a2` A |

The lone syncer's probe before each group.

## The budget, and what it already cuts

25 minutes a stage. The two smokes took 60 s; the pass is allowed 1,380 s
and its time gate cuts what would end past it, the second round's 8-core
group first. **Cut before the first cell**: 1 and 2 cores, `strict` and
`relaxed` (S4 has one round of each); a third round; a trace of the slow
writes by descriptor and offset (`perf trace`, `strace`); a `perf` cell.

## How each question is read, fixed before the cells

- **The wait-out's share (Q6's quantity)**, by cell, B and W: the
  window's delta of `contention_wal_flush_wait_out_us` over the window's
  delta of `commit.wal_flush`'s total in `sys.wait_stats`. It is an upper
  bound on the share of a commit's wait (S4's review: the tally is the
  instance's and includes wait-outs outside a commit). **Q6's bar is the
  order's and the operator's**: the figure is reported against "a
  quarter", and nothing is built on it here.
- **The cold body**: a second is slow when its `flush_write` mean is over
  10 µs (S4's line). **Held** if (i) in every group W's slow seconds are
  under a quarter of B's and W's `flush_write` mean over the window is
  under 10 µs, and (ii) over the B cells the device reads more sectors a
  second in the slow seconds than in the others. **Refuted** if W's slow
  seconds are not fewer than B's in two groups or more. Anything between
  is said as it reads. Beside it, from `files`: the bytes in the cache of
  each pool body at the last line that shows it before it is taken.
- **H6** ("the rate at 4 and 8 cores stays inside the spread because
  commits wait flushes out, and C5 moves it"): **refuted** if the
  wait-out's share is under a quarter in every B and W cell, or if W
  removes the wait-out (under a tenth of B's, a commit) and W's rate is
  still inside the interval its group's two A cells span - then what
  bounds the rate is named from the device's rows (the mean cache flush
  against the rate, over all sixteen cells) or said to be unnamed.
  **Held** if the share is a quarter or more in a B cell and W's rate is
  above its group's A interval in both rounds at that core count.
- **H5**, which S4 left unread: over each B and W cell's window,
  `wal_pool_built`'s delta against `wal_pool_taken`'s; held if built is
  under one in ten of the two together. **R8**: `wal_pool_overflow` and
  the maximum of `wal_pool_held`, reported; no value proposed.
- **The rate**: each B and W beside its group's A interval; with two
  rounds, also the A cells' range by core count. No claim inside it.
- **S4's H4, first clause**, where a B or W window has every body taken:
  the count of log syncs of 262 ms and over, reported beside A's; it does
  not re-read S4's verdict.

Two rounds decide little; the results file says so where it reads.
