# WAL-AB-001 S2, H3: the tag's fixed cost is inside the floor - it holds at `cores` 1 and at `cores` 4 (B - A inside both same-binary controls' ranges in 30 cells of 30)

**H3 reading, one line**: **holds, not refuted** - at `cores = 1` B - A is +0.43 % of A (mean of the 15 cells' medians; the 12 write cells +0.58 %, range of cells -0.75 % to +1.80 %) against an A/A floor of -0.32 % (A2) and -0.02 % (Acopy); at `cores = 4` B - A is +0.12 % (write cells +0.32 %, range -1.85 % to +1.70 %) against -0.47 % and +0.27 %. In every one of the 30 cells the median B - A lies inside the range of both A/A controls' round-by-round differences; the floor's width per cell is the table's `A2 - A` and `Acopy - A` ranges (about +-0.2 us on the 200- and 1,000-row cells of the point shape, up to +-1.5 us on the 10,000-row write cells), and pooled over the 300 paired rounds of a core count its standard error is 0.23 % (1 core) and 0.28 % (4 cores), a 95 % half-width of about 0.5 %. **Below that width the run does not resolve a difference**; the one aggregate that leans away from the floor is `cores = 1`'s pooled paired mean, B - A +0.51 % (sem 0.23 %) beside A/A -0.12 % and -0.04 %, about 2 sem, which no single cell shows and which at 7 us a statement is 35 ns.

## Stamp

| item | value |
|---|---|
| Executed | 2026-12-03 06:54 to 07:04 UTC (15:54 to 16:04 KST), 611.7 s in the driver (the arms' rounds, both core counts, and each count's last run) |
| Worktree / branch | `wal-ab-001-s2-wip` (`/home/ukjin/workspaces/ckdbs/.claude/worktrees/wal-ab-001-s2-wip`) |
| B (measured) | `cc122ae7e`, `git describe --tags` = `v3.6.4-27-gcc122ae7e`; segment format 3 (bytes 4..7 the low 32 bits of SipHash-2-4 under a per-segment key of (lsn, the record's CRC32C, total_len)), superblock 44 |
| A (comparator) | `1c4edbfe8`, the order's opening commit; segment format 2 (bytes 4..7 a CRC32C). Built from `git worktree add --detach` of it at `~/bench-runs/wal-ab-001/srcA`, clean |
| Tree cleanliness (B) | 5 files modified, all documents (`CLAUDE.md`, `docs/inflight/known-gaps.md`, `instructions/v3.5.0/known-gaps-coverage.md`, `instructions/v3.6.0/raft-marks-2026-12-03.md`, `instructions/v3.6.0/workorder-wal-ab-001-recycled-segment-body.md`); no source, header or CMake file differs from `cc122ae7e` |
| Binary provenance | both `Release` (`CMAKE_BUILD_TYPE:STRING=Release` in each cache), built 2026-12-03 01:53 EST (06:53 UTC) in one parallel invocation, after both commits (commit `cc122ae7e` 01:51:24 EST); `kds_server`'s mtime B `01:53:00.67`, A `01:53:01.17` EST |
| Binary copies, measured | `~/bench-runs/wal-ab-001/h3/`: `kds_server.A.1c4edbfe8` sha256 `59297125261455a1...0a90199`, `kds_server.Acopy.1c4edbfe8` (a byte copy of it, same sha256), `kds_server.B.cc122ae7e` sha256 `ec99827bdf3f460d...faa5e6`; full hashes in the archive's `binaries.sha256`. Every server started from a copy |
| Device | data file and WAL under `~/bench-runs/wal-ab-001/h3/data/`: `/dev/mapper/fedora-root`, xfs (`df -T`); not tmpfs. The binaries are on the same device |
| Host | Intel Core Ultra 7 270K Plus, 24 logical CPUs, P cores 0-7, E cores 8-23. Reactors pinned by `reactor_cpus` to CPUs 0 (cores 1) and 0,1,2,3 (cores 4); the driver on CPUs 4-7 (`--driver-cpus`; the server's non-reactor threads inherit it). Everything in CPUs 0-7 |
| Server config | `cores` 1 and 4, `durability = relaxed`, `buffer_pool_frames = 65536`, `log_level = warn`; the last run adds `ash_interval_ms = 100`. Fresh server and fresh data directory per arm per round |
| Driver | `tools/gd_s2_m1.py run`, unmodified (it imports `tools/dk_close.py`'s shapes, preload and CPU reading - `/proc/<pid>/task/*/schedstat` over every thread). Command in the archive's `run.sh`: `--cores 1,4 --sizes 200,1000,10000 --rounds 20 --server-cpus 0,1,2,3 --driver-cpus 4,5,6,7`. Documented in the driver's own docstring; `bench/docs/` is closed (`bench/README.md`) |
| Host load | `/proc/loadavg` before the run `3.24 4.15 3.57`, after `0.61 1.14 2.18`; `cc1plus` 0 in every round (`host_by_round` in `m1.json`). Foreign processes alive and idle: `sqlservr`, two other sessions' `kds_server` (not touched); no foreign build or suite. No hold on a quiet gate |
| Arms | 4 per round: A, A2 (A's binary, a second server), Acopy (A's byte copy at another path), B. One server alive at a time; arm order rotated one place a round, 20 rounds = 5 times each arm in each place |
| Cells | row counts 200, 1,000, 10,000 (the preload: `--sizes`, one `CREATE TABLE ... BTREE` of that many rows); shapes `point` (`SELECT ... WHERE id =`, 1,000 statements a block), `insert1` (engine-issued key), `named` (caller-named key; at 200 rows 200 statements as 200 rows exist), `ixinsert` (one secondary index), `update1` (200 statements a block each). One connection. 20 blocks a cell and arm |
| Previous number | **none on this host for this shape**: the only M1-shape series, `bench/v3.6.2/results-gd-s2-reading-v3.6.2-48-g165faba7f.md`, is on an aarch64 Android/PRoot host and is not set beside these. **This file is the baseline** the next M1 reading on this host is read against |
| PostgreSQL floor | not measured for this shape (a server-CPU A/B between two KDS binaries has no twin) |

## What the run says

**The per-statement server CPU of the segment-format-3 tag is not distinguishable from the same-binary noise on this rig.** A statement here costs 6.6 to 8.1 us of server CPU on a point or a one-row write at `cores = 1` and 7.5 to 9.2 us at `cores = 4` (`named` at 10,000 rows excepted: 11.3 and 12.4 us) (the four-reactor server polls three more cores, 33 ms of CPU a second idle against 11), and B - A is a fraction of a percent of that: the range over the 15 cells is -0.75 % to +1.80 % at one core and -1.85 % to +1.70 % at four, against A/A ranges from -2.9 % to +2.1 %. Reading the write shapes alone (the ones that append records), B - A averages +0.58 % at one core and +0.32 % at four. The `point` shape appends nothing and reads -0.58 % to +0.26 % (1 core) and -1.78 % to -0.16 % (4 cores); it is a control that cannot be affected by the tag, and it sits in the same band as the write shapes.

Two things limit the reading. First, the round-by-round A/A differences have a standard deviation of 3.8 % to 4.9 % of a statement's CPU (300 paired rounds a core count), so one round settles nothing; the 20 rounds a cell bring a cell's median to about +-0.2 to +-1.5 us in range, which is the floor of the table. Second, the pooled paired mean at `cores = 1` for B is +0.51 % (sem 0.23 %) where the two A/A controls read -0.12 % and -0.04 %: a hint of about half a percent that no cell reproduces on its own and that does not appear at `cores = 4` (B +0.18 %, A/A +0.05 % and +0.39 %). H3 says the cost is inside the floor and this run cannot say it is smaller than that; **the bound the run does give is that the tag's cost at `durability = relaxed` is below about 1 % of a statement (70 ns of 7 us) at one core and four.**

**What bounds the measurement.** A statement is 7 us of server CPU, of which, in the last run's `sys.wait_stats`, task time (`cpu.on_cpu`) is 47 % at `cores = 1` and 43 % at `cores = 4`; the rest is the reactor's socket reads, writes and poll loop outside any task. Where the tag's cycles are spent (task or reactor side) was not measured. The rig's floor (about 0.5 % pooled, about 0.2 to 1.8 % per cell) is the width at which it could be seen. **The rig cannot show a cost below that width; a durability-`strict` or a `group` leg - where the tag lengthens the work done before an `fdatasync` and a fixed cost can be hidden or exposed by the wait - was not run** (see "What was cut").

**Row count.** The three sizes carry the same cost for the `point` and the one-row write shapes (6.6 to 8.1 us at one core at 200, 1,000 and 10,000 rows): none of them scales with rows until the preloaded tree deepens or splits (`named` at 10,000 rows, 11.3 us at one core and 12.4 us at four: the cause was not isolated; its client p99 is 232 us, the same in A, A2, Acopy and B). The floor widens with rows - the 10,000-row write cells carry the widest control ranges, +-1.0 to +-1.8 us - (unverified: a block of 200 writes there is about 2 ms of CPU, so one slow event - a page split, a checkpoint - landing in a block would move it; no per-event record was taken to check).

**Engine behaviour this run points at** (documents: `docs/spec/wal.md` for the record format, `docs/spec/sched.md` for the reactor): the reactor's idle CPU is 11.0 to 11.3 ms a second a core, identical across the four arms (A 11,264, A2 11,140, Acopy 11,096, B 11,031 us a second at one core, ranges overlapping; four cores 33.2, 33.1, 33.4, 32.5 ms a second): the segment tag is not on any idle path, and the poll loop - 1.1 % of a core idle, the same order as the floor - is the largest fixed per-server cost in the picture. Nothing here contradicts a design expectation: no document the run touches states a bound on the tag's CPU to compare against beyond H3 itself.

## Results

Every cell is `us of server CPU a statement` (median [min, max] over 20 rounds) unless it says otherwise. The server-CPU reading (not the client latency) is the matrix: a statement's throughput is the inverse and is not reported because the unit under test is CPU, not a rate. `A2 - A` and `Acopy - A` are the A/A floor; a B - A inside both controls' ranges is "no" in the last column.


### `cores = 1`

Idle, each server after its warm-up and before its cells, us of CPU a second of wall (median [min, max] over the rounds): A 11,264 [7,897, 11,536], A2 11,140 [9,709, 11,528], Acopy 11,096 [8,198, 11,493], B 11,031 [8,502, 11,515]; the last run's server 11,179.

| rows | shape | statements a block x rounds | A, us a statement (median [min, max]) | A2 | Acopy | B | A2 - A (median [min, max]) | Acopy - A | B - A | B - A, of A | outside both controls' ranges |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 200 | `point` | 1,000 x 20 | 6.85 [6.65, 7.29] | 6.86 [6.61, 7.08] | 6.89 [6.59, 7.19] | 6.80 [6.66, 7.20] | -0.09 [-0.43, +0.37] | +0.03 [-0.52, +0.37] | -0.04 [-0.51, +0.54] | -0.58 % | no |
| 200 | `insert1` | 200 x 20 | 6.67 [6.60, 6.90] | 6.70 [6.56, 6.95] | 6.71 [6.59, 6.87] | 6.78 [6.62, 6.92] | +0.01 [-0.33, +0.31] | +0.02 [-0.23, +0.26] | +0.06 [-0.05, +0.32] | +0.89 % | no |
| 200 | `named` | 200 x 20 | 7.54 [7.29, 7.72] | 7.48 [7.22, 7.84] | 7.48 [7.35, 7.84] | 7.54 [7.08, 7.79] | -0.03 [-0.39, +0.53] | -0.03 [-0.24, +0.42] | +0.01 [-0.36, +0.35] | +0.13 % | no |
| 200 | `ixinsert` | 200 x 20 | 7.43 [7.22, 7.67] | 7.42 [7.23, 7.71] | 7.48 [7.24, 7.63] | 7.51 [7.29, 7.69] | +0.02 [-0.28, +0.30] | +0.03 [-0.28, +0.26] | +0.07 [-0.17, +0.23] | +0.89 % | no |
| 200 | `update1` | 200 x 20 | 7.10 [7.01, 7.21] | 7.08 [6.99, 7.21] | 7.11 [6.95, 7.23] | 7.13 [7.01, 7.28] | -0.02 [-0.20, +0.14] | +0.00 [-0.22, +0.17] | +0.04 [-0.13, +0.16] | +0.58 % | no |
| 1,000 | `point` | 1,000 x 20 | 6.58 [6.51, 6.80] | 6.59 [6.53, 6.69] | 6.61 [6.50, 6.77] | 6.62 [6.53, 6.74] | -0.01 [-0.19, +0.14] | +0.00 [-0.21, +0.13] | +0.02 [-0.13, +0.17] | +0.26 % | no |
| 1,000 | `insert1` | 200 x 20 | 6.62 [6.53, 6.80] | 6.63 [6.54, 6.76] | 6.65 [6.50, 6.79] | 6.68 [6.56, 6.78] | +0.00 [-0.15, +0.16] | +0.02 [-0.27, +0.13] | +0.03 [-0.08, +0.16] | +0.46 % | no |
| 1,000 | `named` | 200 x 20 | 6.72 [6.66, 7.18] | 6.74 [6.62, 7.17] | 6.71 [6.62, 7.07] | 6.75 [6.67, 7.56] | -0.01 [-0.41, +0.40] | -0.01 [-0.56, +0.36] | +0.03 [-0.43, +0.87] | +0.39 % | no |
| 1,000 | `ixinsert` | 200 x 20 | 7.35 [7.22, 7.69] | 7.35 [7.26, 8.14] | 7.34 [7.13, 7.47] | 7.40 [7.26, 8.59] | +0.04 [-0.37, +0.88] | +0.01 [-0.56, +0.13] | +0.05 [-0.30, +1.17] | +0.68 % | no |
| 1,000 | `update1` | 200 x 20 | 7.29 [6.97, 7.57] | 7.32 [6.97, 7.59] | 7.26 [6.93, 7.65] | 7.24 [6.98, 7.65] | +0.07 [-0.45, +0.48] | -0.01 [-0.62, +0.61] | +0.06 [-0.42, +0.55] | +0.81 % | no |
| 10,000 | `point` | 1,000 x 20 | 6.83 [6.63, 7.08] | 6.77 [6.63, 7.02] | 6.84 [6.68, 7.09] | 6.76 [6.63, 7.07] | -0.05 [-0.39, +0.39] | -0.01 [-0.28, +0.27] | -0.00 [-0.44, +0.32] | -0.06 % | no |
| 10,000 | `insert1` | 200 x 20 | 7.23 [6.69, 8.07] | 7.14 [6.73, 8.03] | 7.27 [6.82, 8.01] | 7.36 [6.66, 8.00] | -0.16 [-1.12, +0.65] | -0.04 [-0.57, +0.66] | +0.13 [-1.41, +0.64] | +1.80 % | no |
| 10,000 | `named` | 200 x 20 | 11.32 [10.71, 12.25] | 11.51 [10.83, 12.60] | 11.37 [10.96, 12.29] | 11.53 [10.94, 12.42] | +0.13 [-1.12, +1.46] | +0.04 [-0.96, +0.96] | +0.09 [-1.03, +1.06] | +0.80 % | no |
| 10,000 | `ixinsert` | 200 x 20 | 8.09 [7.55, 9.09] | 8.02 [7.56, 8.78] | 7.99 [7.33, 8.74] | 8.10 [7.64, 8.93] | -0.20 [-1.44, +0.84] | -0.23 [-1.00, +0.69] | -0.06 [-0.92, +0.76] | -0.75 % | no |
| 10,000 | `update1` | 200 x 20 | 7.41 [7.08, 8.40] | 7.38 [7.16, 8.15] | 7.51 [7.10, 8.15] | 7.38 [7.17, 8.92] | -0.01 [-1.04, +0.82] | +0.15 [-1.08, +0.86] | +0.02 [-1.14, +1.68] | +0.21 % | no |

Client latency, us a statement, every round pooled (p0 / p25 / p50 / p95 / p99):

| rows | shape | A | A2 | Acopy | B |
|---|---|---|---|---|---|
| 200 | `point` | 18 / 18 / 18 / 20 / 74 | 17 / 18 / 19 / 20 / 58 | 17 / 18 / 19 / 20 / 56 | 17 / 18 / 18 / 20 / 51 |
| 200 | `insert1` | 15 / 15 / 15 / 16 / 25 | 15 / 15 / 15 / 16 / 25 | 14 / 15 / 15 / 16 / 25 | 15 / 15 / 16 / 16 / 24 |
| 200 | `named` | 14 / 15 / 15 / 16 / 31 | 14 / 15 / 15 / 16 / 31 | 14 / 15 / 15 / 16 / 31 | 14 / 15 / 15 / 16 / 30 |
| 200 | `ixinsert` | 15 / 16 / 16 / 17 / 28 | 15 / 16 / 16 / 17 / 30 | 15 / 16 / 16 / 17 / 30 | 15 / 16 / 16 / 17 / 27 |
| 200 | `update1` | 15 / 16 / 16 / 17 / 18 | 15 / 16 / 16 / 17 / 18 | 15 / 16 / 16 / 17 / 18 | 15 / 16 / 16 / 17 / 18 |
| 1,000 | `point` | 18 / 18 / 19 / 19 / 20 | 18 / 18 / 19 / 20 / 21 | 18 / 18 / 19 / 20 / 20 | 18 / 18 / 19 / 19 / 20 |
| 1,000 | `insert1` | 15 / 15 / 15 / 16 / 30 | 15 / 15 / 16 / 16 / 30 | 15 / 15 / 16 / 16 / 26 | 15 / 15 / 16 / 16 / 27 |
| 1,000 | `named` | 14 / 15 / 15 / 16 / 38 | 14 / 15 / 15 / 16 / 38 | 14 / 15 / 15 / 16 / 37 | 14 / 15 / 15 / 16 / 36 |
| 1,000 | `ixinsert` | 15 / 16 / 16 / 17 / 44 | 15 / 16 / 16 / 18 / 47 | 15 / 16 / 16 / 17 / 32 | 15 / 16 / 16 / 17 / 44 |
| 1,000 | `update1` | 15 / 16 / 16 / 17 / 30 | 15 / 16 / 16 / 17 / 31 | 15 / 16 / 16 / 17 / 30 | 15 / 16 / 16 / 17 / 30 |
| 10,000 | `point` | 18 / 18 / 19 / 20 / 27 | 18 / 18 / 19 / 20 / 23 | 18 / 18 / 19 / 20 / 23 | 18 / 18 / 19 / 20 / 24 |
| 10,000 | `insert1` | 15 / 15 / 16 / 18 / 60 | 15 / 15 / 16 / 18 / 59 | 15 / 15 / 16 / 20 / 160 | 15 / 15 / 16 / 20 / 161 |
| 10,000 | `named` | 14 / 15 / 15 / 49 / 232 | 14 / 15 / 15 / 43 / 235 | 14 / 15 / 15 / 51 / 231 | 14 / 15 / 15 / 36 / 237 |
| 10,000 | `ixinsert` | 15 / 16 / 16 / 29 / 236 | 15 / 16 / 16 / 28 / 236 | 15 / 16 / 16 / 20 / 203 | 15 / 16 / 16 / 27 / 216 |
| 10,000 | `update1` | 15 / 16 / 16 / 18 / 178 | 15 / 16 / 16 / 18 / 74 | 15 / 16 / 16 / 18 / 207 | 15 / 16 / 16 / 18 / 188 |

Waits (last run): B's binary on a server of its own, `ash_interval_ms = 100`, every cell once more.

| rows | shape | window | statements | server CPU, us a statement | `sys.ash` ring after the cell, cumulative since the server's start | by core / state / event / class |
|---|---|---|---|---|---|---|
| 200 | `point` | 0.019 s | 1,000 | 6.66 | 0 | none |
| 200 | `insert1` | 0.003 s | 200 | 6.80 | 0 | none |
| 200 | `named` | 0.003 s | 200 | 7.49 | 0 | none |
| 200 | `ixinsert` | 0.003 s | 200 | 7.59 | 0 | none |
| 200 | `update1` | 0.003 s | 200 | 7.07 | 0 | none |
| 1,000 | `point` | 0.019 s | 1,000 | 6.64 | 0 | none |
| 1,000 | `insert1` | 0.003 s | 200 | 6.67 | 0 | none |
| 1,000 | `named` | 0.004 s | 200 | 12.85 | 1 | 0 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 1,000 | `ixinsert` | 0.003 s | 200 | 7.51 | 1 | 0 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 1,000 | `update1` | 0.003 s | 200 | 7.49 | 1 | 0 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `point` | 0.02 s | 1,000 | 6.82 | 1 | 0 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `insert1` | 0.004 s | 200 | 7.42 | 1 | 0 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `named` | 0.006 s | 200 | 12.21 | 1 | 0 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `ixinsert` | 0.004 s | 200 | 8.11 | 1 | 0 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `update1` | 0.005 s | 200 | 7.25 | 1 | 0 / RUNNABLE / cpu.on_cpu / CPU: 1 |

### `cores = 4`

Idle, each server after its warm-up and before its cells, us of CPU a second of wall (median [min, max] over the rounds): A 33,205 [29,477, 34,722], A2 33,139 [29,525, 34,876], Acopy 33,438 [29,749, 34,499], B 32,548 [28,787, 34,531]; the last run's server 33,319.

| rows | shape | statements a block x rounds | A, us a statement (median [min, max]) | A2 | Acopy | B | A2 - A (median [min, max]) | Acopy - A | B - A | B - A, of A | outside both controls' ranges |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 200 | `point` | 1,000 x 20 | 7.64 [7.20, 8.09] | 7.55 [7.36, 7.86] | 7.63 [7.32, 7.82] | 7.46 [7.23, 7.89] | -0.11 [-0.48, +0.28] | -0.04 [-0.61, +0.50] | -0.14 [-0.74, +0.29] | -1.78 % | no |
| 200 | `insert1` | 200 x 20 | 7.59 [7.19, 7.81] | 7.58 [7.33, 8.14] | 7.60 [7.47, 7.87] | 7.70 [7.37, 8.30] | +0.10 [-0.32, +0.42] | +0.04 [-0.25, +0.38] | +0.13 [-0.43, +0.79] | +1.70 % | no |
| 200 | `named` | 200 x 20 | 8.44 [8.04, 8.75] | 8.37 [8.16, 9.28] | 8.43 [7.93, 9.02] | 8.56 [7.60, 9.06] | -0.06 [-0.54, +0.85] | +0.03 [-0.31, +0.49] | +0.13 [-0.92, +0.83] | +1.56 % | no |
| 200 | `ixinsert` | 200 x 20 | 8.26 [7.86, 8.78] | 8.31 [8.07, 8.72] | 8.29 [8.01, 9.03] | 8.23 [7.95, 8.83] | +0.02 [-0.62, +0.65] | +0.04 [-0.57, +0.50] | +0.02 [-0.68, +0.80] | +0.28 % | no |
| 200 | `update1` | 200 x 20 | 7.99 [7.60, 8.38] | 7.94 [7.56, 8.47] | 7.97 [7.68, 8.38] | 8.07 [7.79, 8.32] | -0.09 [-0.59, +0.46] | +0.01 [-0.47, +0.60] | +0.11 [-0.30, +0.45] | +1.40 % | no |
| 1,000 | `point` | 1,000 x 20 | 7.50 [7.33, 7.65] | 7.51 [7.33, 7.68] | 7.54 [7.32, 7.73] | 7.46 [7.31, 7.63] | +0.01 [-0.21, +0.29] | +0.02 [-0.13, +0.30] | -0.01 [-0.32, +0.22] | -0.16 % | no |
| 1,000 | `insert1` | 200 x 20 | 7.53 [7.32, 7.85] | 7.48 [7.34, 7.75] | 7.57 [7.29, 7.77] | 7.55 [7.30, 8.16] | -0.04 [-0.51, +0.34] | -0.00 [-0.45, +0.25] | +0.02 [-0.29, +0.84] | +0.25 % | no |
| 1,000 | `named` | 200 x 20 | 7.71 [7.41, 8.43] | 7.55 [7.35, 8.00] | 7.68 [7.27, 8.21] | 7.63 [7.42, 8.16] | -0.12 [-0.87, +0.42] | -0.13 [-0.69, +0.79] | -0.14 [-0.58, +0.62] | -1.85 % | no |
| 1,000 | `ixinsert` | 200 x 20 | 8.29 [8.05, 8.88] | 8.29 [8.05, 8.94] | 8.32 [7.95, 8.64] | 8.41 [8.04, 8.61] | +0.02 [-0.41, +0.82] | +0.08 [-0.64, +0.31] | +0.09 [-0.31, +0.54] | +1.08 % | no |
| 1,000 | `update1` | 200 x 20 | 8.31 [7.85, 8.76] | 8.25 [8.00, 8.70] | 8.38 [7.78, 8.81] | 8.34 [7.79, 8.74] | -0.06 [-0.66, +0.69] | +0.01 [-0.86, +0.96] | +0.05 [-0.59, +0.74] | +0.55 % | no |
| 10,000 | `point` | 1,000 x 20 | 7.58 [7.36, 7.98] | 7.59 [7.40, 7.72] | 7.70 [7.41, 7.85] | 7.54 [7.43, 7.90] | +0.01 [-0.30, +0.20] | +0.07 [-0.47, +0.43] | -0.01 [-0.28, +0.40] | -0.19 % | no |
| 10,000 | `insert1` | 200 x 20 | 8.39 [7.89, 9.41] | 8.26 [7.58, 10.17] | 8.37 [7.87, 9.21] | 8.38 [7.97, 9.28] | -0.23 [-1.83, +1.69] | -0.04 [-1.49, +0.85] | -0.01 [-0.93, +1.03] | -0.08 % | no |
| 10,000 | `named` | 200 x 20 | 12.36 [12.01, 13.41] | 12.55 [11.89, 13.60] | 12.60 [11.91, 13.53] | 12.65 [11.55, 13.57] | +0.10 [-0.78, +1.16] | +0.14 [-0.56, +1.15] | +0.18 [-0.60, +1.29] | +1.45 % | no |
| 10,000 | `ixinsert` | 200 x 20 | 9.15 [8.84, 9.95] | 9.09 [8.42, 10.29] | 9.31 [8.59, 10.47] | 9.02 [8.27, 10.27] | -0.25 [-1.53, +1.30] | +0.07 [-1.32, +1.51] | -0.13 [-1.09, +1.31] | -1.39 % | no |
| 10,000 | `update1` | 200 x 20 | 8.89 [8.38, 9.61] | 9.03 [8.38, 10.16] | 8.98 [8.44, 10.06] | 8.82 [8.40, 10.43] | +0.13 [-0.79, +1.28] | +0.08 [-0.74, +0.98] | -0.09 [-0.97, +1.83] | -1.06 % | no |

Client latency, us a statement, every round pooled (p0 / p25 / p50 / p95 / p99):

| rows | shape | A | A2 | Acopy | B |
|---|---|---|---|---|---|
| 200 | `point` | 17 / 18 / 18 / 20 / 52 | 18 / 18 / 19 / 20 / 34 | 18 / 18 / 19 / 20 / 51 | 17 / 18 / 18 / 19 / 24 |
| 200 | `insert1` | 15 / 15 / 16 / 17 / 24 | 15 / 15 / 16 / 17 / 26 | 15 / 15 / 16 / 17 / 26 | 14 / 15 / 16 / 17 / 25 |
| 200 | `named` | 14 / 15 / 15 / 16 / 31 | 14 / 15 / 15 / 16 / 31 | 14 / 15 / 15 / 16 / 31 | 14 / 15 / 15 / 16 / 31 |
| 200 | `ixinsert` | 15 / 16 / 16 / 17 / 29 | 15 / 16 / 16 / 17 / 30 | 15 / 16 / 16 / 17 / 30 | 15 / 16 / 16 / 17 / 31 |
| 200 | `update1` | 15 / 16 / 16 / 17 / 22 | 15 / 16 / 16 / 17 / 22 | 15 / 16 / 16 / 17 / 22 | 15 / 16 / 16 / 17 / 22 |
| 1,000 | `point` | 18 / 18 / 19 / 20 / 21 | 18 / 19 / 19 / 20 / 20 | 18 / 19 / 19 / 20 / 21 | 18 / 18 / 19 / 19 / 20 |
| 1,000 | `insert1` | 14 / 15 / 16 / 17 / 30 | 15 / 15 / 16 / 17 / 30 | 15 / 15 / 16 / 17 / 30 | 15 / 15 / 16 / 17 / 30 |
| 1,000 | `named` | 14 / 15 / 15 / 18 / 40 | 14 / 15 / 15 / 17 / 37 | 14 / 15 / 15 / 17 / 42 | 14 / 15 / 15 / 17 / 43 |
| 1,000 | `ixinsert` | 15 / 16 / 16 / 17 / 41 | 15 / 16 / 16 / 17 / 37 | 15 / 16 / 16 / 17 / 46 | 15 / 16 / 16 / 18 / 43 |
| 1,000 | `update1` | 15 / 16 / 16 / 17 / 31 | 15 / 16 / 16 / 17 / 26 | 15 / 16 / 16 / 17 / 30 | 15 / 16 / 16 / 17 / 33 |
| 10,000 | `point` | 18 / 18 / 19 / 20 / 36 | 18 / 18 / 19 / 20 / 25 | 18 / 18 / 19 / 20 / 40 | 17 / 18 / 18 / 20 / 22 |
| 10,000 | `insert1` | 15 / 15 / 16 / 25 / 203 | 15 / 15 / 16 / 23 / 205 | 15 / 15 / 16 / 23 / 210 | 15 / 15 / 16 / 23 / 189 |
| 10,000 | `named` | 14 / 15 / 15 / 43 / 238 | 14 / 15 / 15 / 49 / 237 | 14 / 15 / 15 / 45 / 250 | 14 / 15 / 15 / 49 / 243 |
| 10,000 | `ixinsert` | 15 / 16 / 16 / 35 / 234 | 15 / 16 / 16 / 34 / 240 | 15 / 16 / 16 / 36 / 240 | 15 / 16 / 16 / 28 / 215 |
| 10,000 | `update1` | 15 / 16 / 16 / 30 / 224 | 15 / 16 / 16 / 30 / 228 | 15 / 16 / 16 / 30 / 228 | 15 / 16 / 16 / 28 / 217 |

Waits (last run): B's binary on a server of its own, `ash_interval_ms = 100`, every cell once more.

| rows | shape | window | statements | server CPU, us a statement | `sys.ash` ring after the cell, cumulative since the server's start | by core / state / event / class |
|---|---|---|---|---|---|---|
| 200 | `point` | 0.019 s | 1,000 | 7.59 | 0 | none |
| 200 | `insert1` | 0.003 s | 200 | 7.88 | 0 | none |
| 200 | `named` | 0.003 s | 200 | 8.76 | 0 | none |
| 200 | `ixinsert` | 0.003 s | 200 | 8.48 | 0 | none |
| 200 | `update1` | 0.003 s | 200 | 8.37 | 0 | none |
| 1,000 | `point` | 0.021 s | 1,000 | 8.77 | 1 | 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 1,000 | `insert1` | 0.003 s | 200 | 7.26 | 1 | 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 1,000 | `named` | 0.003 s | 200 | 7.64 | 1 | 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 1,000 | `ixinsert` | 0.003 s | 200 | 8.39 | 1 | 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 1,000 | `update1` | 0.003 s | 200 | 8.52 | 1 | 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `point` | 0.02 s | 1,000 | 7.61 | 1 | 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `insert1` | 0.003 s | 200 | 7.92 | 1 | 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `named` | 0.007 s | 200 | 12.80 | 1 | 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `ixinsert` | 0.005 s | 200 | 9.21 | 1 | 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |
| 10,000 | `update1` | 0.004 s | 200 | 9.20 | 1 | 1 / RUNNABLE / cpu.on_cpu / CPU: 1 |


## Waits (last run)

The last run of each core count (B's binary, `ash_interval_ms = 100`, every cell once more; its CPU is in no arm's figure) collected its waits as `bench/README.md` asks. The tables above carry `sys.ash` as read after each cell; the exact figures are `sys.wait_stats` read before and after each block (raw reads in `m1.json`, `waits_last_run`):

| | `cores = 1` | `cores = 4` |
|---|---|---|
| Statements in the 15 blocks | 5,400 (3 x 1,000 point + 12 x 200 writes; the counters' 5,430 waits include the driver's own reads) | 5,400 |
| Server CPU in the blocks (schedstat, all threads) | 39,816 us | 44,851 us |
| `cpu.on_cpu` (task time, class CPU) | 18,532 us = 46.5 % (all on core 0) | 19,514 us = 43.5 % (core 1 holds 19,513: the one session's core) |
| `sched.run_queue` (class Scheduler) | 1,507 us = 3.8 %, 5,430 waits | 1,577 us = 3.5 %, 5,430 waits |
| `commit.wal_flush`, `commit.ceiling_wait` and every other event | 0 (no event with a count or time in any block) | 0 |
| Not in any wait event | 49.7 %: socket read/write syscalls and the reactor's poll loop outside a task | 53.0 % |
| Block windows | 3 ms (200 writes) to 21 ms (1,000 point statements) | 3 ms to 21 ms |
| `sys.ash` samples | 8 groups of 1 sample (`RUNNABLE / cpu.on_cpu / CPU`) across the 15 cells' ring reads | 10 |

What the sampler cannot show: at 10 Hz a 3 ms block is sampled 0 or 1 times, so `sys.ash` says nothing per cell; it never shows ON_CPU (CPU reads as RUNNABLE), and `idle.client` is never sampled (`docs/spec/sys-views.md` section 6.7). A decomposition of a statement into fsync, write statement, read, socket round trip and lock wait is **not meaningful at `durability = relaxed`**: no commit waits for a flush (`commit.wal_flush` is 0), there is one connection so no lock or conflict wait, and the client round trip (`p50` 15 to 19 us) is not the quantity measured; what the wait events can attribute is the 3.5 to 3.8 % of run-queue and the 43 to 47 % of task CPU above. The remaining half of the server's CPU has no wait-event name.

## Client latency

The tables above give the client-side latency of every arm and cell, pooled over the 20 rounds, p0 / p25 / p50 / p95 / p99 in us; each statement's count is `statements a block x 20 rounds` (20,000 for `point`, 4,000 for a write shape; 200-row `named`: 4,000). It is the Python client's round trip, a figure the tag's CPU is a small part of: p0 14 to 18 us and p50 15 to 19 us in every arm at 1,000 rows, the arms within 1 us of each other at p0 to p50. p99 at 10,000 rows is a tail the arms share (`named` 231 to 237 us in all four at one core). It is shown for the shape of the distribution, not for H3.

## What was cut for the 25-minute budget, and what did not run

The measurement took 13 minutes wall from the first command (build: 55 s; driver: 611.7 s), inside the 25.

- **Not executed: `durability = strict` and `group`** for either core count. M1 as `dk_close.py` and `gd_s2_m1.py` fix it is `relaxed`; a leg where the commit waits for `fdatasync` would show whether the tag lengthens the sync's critical path. H3's wording ("per-statement server CPU on DK's M1 rig") does not need it; the stated extreme-of-the-axis rule (rule 4b) does, so this is an open cell, not a covered one.
- **Not executed: a multi-session or saturating load.** One connection, one session's core; at `cores = 4` three reactors only poll.
- **Not executed: any change of the rig** - the driver is unmodified. An `ash`-sampled last run is one run per core count, not a repeated cell.
- **Not cut**: all five shapes, three sizes (200, 1,000, 10,000), both core counts, A/A with two controls, 20 rounds (the driver's default is 8; the first launch used 4 rounds and was stopped after its first round, 14 s, to raise the round count - its output was deleted, its server was stopped by its pid).

## Simulation corpus (S2's "simulator green" gate; outside the 25 minutes)

`scripts/sim.sh` with `SIM_BIN=build-release/ckdbs-sim` (B's release simulator, built from `cc122ae7e`): **290 runs, 0 failures, exit 0, 26 s wall**. 10 seeds: the 6 committed seeds of `tests/testdata/sim_seeds.txt` and the 4 fresh ones derived from today's date (20261203000 to 20261203003), each across the modes, fault sets and profiles the script runs, plus the per-seed `pair` and `view-diff` checks (`sim.out` in the archive). **Skipped by the script: the multi-core smoke - `build-release/ckdbs-sim-mc` was not built** (only `kds_server` and `ckdbs-sim` were), so that half is **not executed**. The unit suite (`scripts/test.sh`) was not run by this measurement; no engine code was changed.

## Archive

`bench/v3.6.4/archive/wal-ab-001-s2-h3-v3.6.4-27-gcc122ae7e/`: `m1.json` (every round's CPU a statement per arm, latency summaries, the last run's wait reads, host state per round), `tables.md` (the driver's `report` output), `heartbeat.txt`, `run.sh`, `run.out`, `loadavg_before.txt`, `binaries.sha256`, `build.sh`, `an.py` and `an2.py` (the aggregate and wait-delta readings quoted above), `sim.sh` and `sim.out`.
