# TMPL-AA-001's close: the overhead A/B on the archive's C01 and C02, `templates mixed`, under `DEV-TMPFS`

[measured] **Arm B (the closing commit) does not read slower than arm A (the
opening commit) on the existing workload, and the C01 cell is too noisy to
read a delta smaller than about ten percent.** C02, the cell that reached its
limit and held steady, reads B/A of the three reps' NOPM at 0.991, 1.006 and
0.992 (median of medians 1.006), inside its own 2.9 % arm-to-arm spread, with
server CPU an operation at 550 to 573 µs (A) against 552 to 577 µs (B) and
every transaction type's p50 and p99 inside the rep spread. C01 reads +2.9 %,
+4.7 % and -5.3 % in its three paired reps: the sign changes with the rep, and
the arm's own spread is 12.2 % (A) and 24.0 % (B), so the cell supports no
finding in either direction. The work this milestone added (`OPTIONAL`
carriage, a `SUM` carriage, the `ORDER BY ... LIMIT` first-rows walk of a
locking read) is not reached by this driver's statements; what the workload
does reach is the new `ParseBoundValue` on every compared value, and that
shows no server-CPU cost.

## Stamp

| | |
|---|---|
| Date and time executed | 2026-12-08 17:59:58 to 18:30:32 UTC (2026-12-09 02:59:58 to 03:30:32 (KST)); builds 17:57 UTC |
| Branch | `worktree-tmpl-aa-001-delivery-as-one-call` (worktree `tmpl-aa-001-delivery-as-one-call`); tree clean at the start (`git status` empty) |
| Arm A (opening) | `61a0993ec`, `git describe --tags` = `v3.6.24-7-g61a0993ec`: the commit TMPL-AA-001 opened from (its parent of `3d06aa346`, "TMPL-AA-001 opened and S0 landed") |
| Arm B (closing) | `76921a8c9`, `git describe --tags` = **`v3.6.24-10-g76921a8c9`** (S1 to S5) |
| Binary provenance | each arm built fresh from `git archive <commit>` into `~/bench-runs/tmpl-aa-001-close/src-A` and `src-B` (`cmake -DCMAKE_BUILD_TYPE=Release -DKDS_BUILD_SIM=OFF -DKDS_WAL_SEGMENT_POOL=ON`, target `kds_server`), so each binary is its commit's tree and no other agent's build touches it. Both built 2026-12-08 12:57:56 EST (17:57:56 UTC), after both commits (HEAD's commit time 12:53:51 EST). Servers started from copies in `~/bench-runs/tmpl-aa-001-close/bin/`: A `b3c0f2d1d06c7880...`, B `2a49e339ead0156f...` (full hashes in `archive/.../binaries-sha256.txt`) |
| Build type | Release (both) |
| Method | **`DEV-TMPFS`**: the WAL directory (`wal_dir`) on `/dev/shm` (tmpfs), a fresh copy per cell and removed after it. The data file is on disk (`~/bench-runs/tmpl-aa-001-close/runs/<cell>/data`, XFS `/dev/mapper/fedora-root` on `nvme0n1`), a fresh reflink copy per cell. No device is in the log's path: the commit's sync is free, which makes the engine's own CPU the limit |
| Device | log: tmpfs. Data file and checkpoints: `nvme0n1` (Sandisk Optimus 5100), XFS; the device state was not probed (not a `DEV-GATED` run) |
| Server | `cores = 8`, `reactor_cpus = 0..7`, server under `taskset -c 0-7` (P cores) in a systemd user scope (`MemoryMax=8G`), `durability = group`, `buffer_pool_frames = 131072` (1 GiB), every other key of the archive's `KDS-0029` config (`checkpoint_interval_ms 15000`, `checkpoint_spread_percent 90`, `disk_queue = ring`, ...), only `wal_dir` added. Rep 3 of each cell also `ash_interval_ms = 100` (both arms) |
| Driver | the archive's `oltpc` (`~/workspaces/db-perf-archive/harness/oltpc`, archive HEAD `01a29ad`; sha256 of the copy used `7ac5ca5c7a7d0586...`), mode `templates mixed` (NewOrder and Payment as `CALL`s of registered templates, the other three as client statements), `--terminals 16`, driver under `taskset -c 8-11`, collector under CPU 12. `--layout mixed` (the archive's per-table storage kinds) |
| Scenario cells | **C01** = 10 warehouses (data file 2.7 GB, larger than the 1 GiB pool), **C02** = 1 warehouse, both with 16 terminals and no think or keying time, as the archive's scenarios define them |
| Window | **30 s ramp-up + 90 s measured** a cell (the archive's scenarios use 120 s + 600 s: cut to fit the 80-minute budget, see "What was cut"), 3 reps a cell, arms alternated AB, BA, AB per case |
| Load | one base data set per case, loaded once with arm A's binary (`oltpc load`, 4 threads, seed 1), so both arms start from the same bytes; the first cell of arm B mounts a file arm A wrote (same `kSuperBlockVersion`; nothing in the milestone moves it) |
| Host quiet | `pgrep cc1plus` 0 and no other `kds_server` at the start of every cell (`host.json`); load average at cell start 2.7 to 6.8 (the harness's own leftovers and the host's background; the builds had finished). No `ctest` or other build ran |
| Raw | `bench/v3.6.24/archive/tmpl-aa-001-close-v3.6.24-10-g76921a8c9/` (per-cell `driver.json`, `cpu.json`, `checks.json`, `host.json`, `ash.json` for rep 3, `collect-waits.json`, plus `run.py`, `agg*.py`, `summary.json`) |

These are relative figures: each ratio is read inside one window, under one
method (`bench/README.md`, "A figure is relative evidence only"). No earlier
results file is a baseline here; none is cited. PostgreSQL was not measured
for this shape (the question is a version A/B, the floor does not bear on
it).

## Mapping from the driver's flags to the cell

`oltpc run --warehouses W --terminals 16 --rampup 30 --measure 90 --templates
mixed`: W = 10 is C01 and W = 1 is C02; row counts are the TPC-C-shaped
loader's (W warehouses, 10 districts each, 3,000 customers a district, 100,000
items, stock W x 100,000). The row-set size sweep of `bench/README.md` rule 9
does not apply to this driver: its cardinality is the warehouse count, and
C01 (10) and C02 (1) are the two sizes the archive's scenarios define. A
third size was not run; neither C01 nor C02 changes row count within a cell.

## Result

Per-cell figures. `NOPM` is the driver's (NewOrder commits a minute), `tps` is
every committed transaction over the 90 s window, server CPU an operation is
the server cgroup's `cpu.stat usage_usec` over the driver's own window
divided by the window's commits (server CPU is reported and never a bar,
`bench/README.md`, "What a change is judged by"). A "failed" count is a
transaction the driver gave up on; every cell's TPC-C consistency conditions
1 to 4 (`oltpc check`) passed after the cell.

| case | rep (order) | arm | NOPM | tps (all commits) | server CPU/tx (µs) | server cores busy | aborts | failed | checks |
|---|---|---|---|---|---|---|---|---|---|
| C01 | 1 (AB) | A | 126,115 | 4,598 | 1,324 | 6.09 | 10 | 1 | pass |
| C01 | 1 (AB) | B | 129,775 | 4,734 | 1,292 | 6.12 | 11 | 1 | pass |
| C01 | 2 (BA) | B | 136,057 | 5,002 | 1,285 | 6.43 | 2 | 0 | pass |
| C01 | 2 (BA) | A | 129,927 | 4,785 | 1,300 | 6.22 | 0 | 0 | pass |
| C01 | 3 (AB, ASH) | A | 115,836 | 4,261 | 1,597 | 6.81 | 0 | 0 | pass |
| C01 | 3 (AB, ASH) | B | 109,742 | 4,008 | 1,745 | 6.99 | 0 | 0 | pass |
| C02 | 1 (AB) | A | 208,775 | 7,736 | 550 | 4.26 | 11 | 0 | pass |
| C02 | 1 (AB) | B | 206,892 | 7,668 | 552 | 4.23 | 9 | 0 | pass |
| C02 | 2 (BA) | B | 205,995 | 7,644 | 556 | 4.25 | 10 | 0 | pass |
| C02 | 2 (BA) | A | 204,865 | 7,602 | 560 | 4.25 | 14 | 0 | pass |
| C02 | 3 (AB, ASH) | A | 202,965 | 7,519 | 573 | 4.31 | 6 | 0 | pass |
| C02 | 3 (AB, ASH) | B | 201,409 | 7,462 | 577 | 4.30 | 7 | 0 | pass |

The `failed` of 1 in C01 rep 1 is the same in both arms: a `KDS 10` refusal
"row id=4010003656 is held by transaction 761823, which has not decided after
1000 ms; the write hit the lock-wait fault net". It is a lock-wait net
reaching a holder, in an arm that is not B, so it is not a result of this
milestone. It is recorded and not investigated here.

Paired reading (B over A inside each rep, then over the medians):

| case | metric | A reps 1-3 | B reps 1-3 | B/A per rep | B/A of medians | arm's own spread (max/min - 1) |
|---|---|---|---|---|---|---|
| C01 | NOPM | 126,115, 129,927, 115,836 | 129,775, 136,057, 109,742 | 1.029, 1.047, 0.947 | 1.029 | A 12.2 %, B 24.0 % |
| C01 | tps | 4,598, 4,785, 4,261 | 4,734, 5,002, 4,008 | 1.030, 1.045, 0.941 | 1.030 | A 12.3 %, B 24.8 % |
| C01 | server CPU/tx (µs) | 1,324, 1,300, 1,597 | 1,292, 1,285, 1,745 | 0.976, 0.988, 1.092 | 0.976 | A 22.9 %, B 35.8 % |
| C02 | NOPM | 208,775, 204,865, 202,965 | 206,892, 205,995, 201,409 | 0.991, 1.006, 0.992 | 1.006 | A 2.9 %, B 2.7 % |
| C02 | tps | 7,736, 7,602, 7,519 | 7,668, 7,644, 7,462 | 0.991, 1.006, 0.992 | 1.006 | A 2.9 %, B 2.8 % |
| C02 | server CPU/tx (µs) | 550, 560, 573 | 552, 556, 577 | 1.003, 0.993, 1.006 | 0.993 | A 4.2 %, B 4.5 % |

**The noise floor is read from the run.** Arm A and arm B each repeat the same
configuration three times, so the spread between an arm's own reps is the
floor: C02 3 %, C01 12 % to 25 %. Every C02 delta (-0.9 % to +0.6 %) is inside
3 %. Every C01 delta (+2.9 %, +4.7 %, -5.3 %) is inside 12 % and changes sign.
Part of C01's spread is a trend, not randomness: both arms read lowest in rep
3, the rep that also ran `ash_interval_ms = 100` (and C01 had been running
about 25 minutes, with a 2.7 GB data file checkpointed to the NVMe every 15
s), so rep 3 mixes ASH, a longer-running host and the arm. Reps 1 and 2 alone
(no ASH, arms in both orders) read B/A 1.029 and 1.047 for C01 NOPM, and rep 3
reads 0.947; with three reps this does not separate a +3 % from a -5 %. **The
cell was not run longer or with more reps: the question (does B lose
throughput) is answered "no loss resolvable"; "B gains" is not claimed.**

### Latency by transaction type (medians of the 3 reps per arm)

The archive's driver reports p50, p90, p95, p99, p99.9 and max a type; it
emits no p0 or p25, and the driver is read-only here, so those two columns
that `bench/README.md` rule 6 asks for are not available. The operation count
is the median of the 3 reps' commits in the 90 s window.

**C01** (10 warehouses)

| type | arm | commits | p50 ms | p90 ms | p95 ms | p99 ms | p99.9 ms | max ms |
|---|---|---|---|---|---|---|---|---|
| NewOrder | A | 189,173 | 4.019 | 11.316 | 16.226 | 31.393 | 97.300 | 7,717.8 |
| NewOrder | B | 194,662 | 3.964 | 10.172 | 15.008 | 31.088 | 87.771 | 8,058.2 |
| Payment | A | 180,144 | 0.548 | 2.328 | 3.390 | 9.294 | 30.753 | 1,100.8 |
| Payment | B | 184,810 | 0.536 | 2.210 | 3.033 | 8.252 | 30.978 | 8,002.3 |
| OrderStatus | A | 16,501 | 0.898 | 4.009 | 5.975 | 18.951 | 49.162 | 293.8 |
| OrderStatus | B | 16,987 | 0.875 | 4.072 | 6.168 | 16.310 | 64.456 | 438.2 |
| StockLevel | A | 16,807 | 2.700 | 5.046 | 6.282 | 9.218 | 29.657 | 179.9 |
| StockLevel | B | 17,257 | 2.549 | 4.699 | 5.494 | 8.704 | 39.207 | 172.8 |
| Delivery (queued) | A | 11,834 | 16,577 | 20,977 | 25,122 | 26,177 | 26,917 | 27,174 |
| Delivery (queued) | B | 12,013 | 17,963 | 26,086 | 27,324 | 29,472 | 32,456 | 32,677 |

**C02** (1 warehouse)

| type | arm | commits | p50 ms | p90 ms | p95 ms | p99 ms | p99.9 ms | max ms |
|---|---|---|---|---|---|---|---|---|
| NewOrder | A | 307,298 | 1.215 | 2.767 | 3.546 | 5.467 | 9.037 | 44.5 |
| NewOrder | B | 308,993 | 1.212 | 2.755 | 3.526 | 5.488 | 9.299 | 44.4 |
| Payment | A | 294,477 | 3.161 | 5.737 | 6.743 | 9.183 | 19.278 | 85.5 |
| Payment | B | 296,100 | 3.147 | 5.707 | 6.726 | 9.208 | 20.429 | 60.2 |
| OrderStatus | A | 27,413 | 0.167 | 0.633 | 0.976 | 1.883 | 4.840 | 29.6 |
| OrderStatus | B | 27,524 | 0.167 | 0.640 | 0.995 | 1.940 | 4.289 | 25.8 |
| StockLevel | A | 27,537 | 0.717 | 1.531 | 1.876 | 2.735 | 4.404 | 14.0 |
| StockLevel | B | 27,506 | 0.707 | 1.516 | 1.863 | 2.814 | 4.851 | 24.6 |
| Delivery (queued) | A | 27,457 | 9.554 | 31.565 | 40.940 | 61.792 | 96.484 | 117.6 |
| Delivery (queued) | B | 27,617 | 8.899 | 30.681 | 40.387 | 59.905 | 78.523 | 124.7 |

Reading: C02's p50 and p99 differ by at most 6.9 % (Delivery p50, 9.554 vs
8.899 ms; the three reps' own A range for that cell is 9.155 to 9.686 and B's
8.557 to 9.276, so even that is a few percent inside a queue-dominated
number) and by at most 1 % to 3 % for NewOrder and Payment, which the
templates carry. C01's NewOrder and Payment p50 differ by 1.4 % and 2.2 %,
p99 by 1.0 % and 11.2 %; the p99 spread across an arm's own three C01 reps is
27.3 to 36.0 ms for NewOrder, so none is a finding. Delivery in this driver
is a queued background worker, not a terminal's transaction: its "latency" is
the time from enqueue to commit and in C01 it is 17 to 26 **seconds**, a queue
depth, not a statement cost; it moves with the arm only inside the rep range
(A 13.5 to 21.3 s, B 15.7 to 19.5 s).

## Waits (the last rep of each cell, ASH on)

Rep 3 of each cell ran with `ash_interval_ms = 100`. `sys.ash` rows at the end
of the cell (samples of non-idle tasks, 8 cores, one row a task a sample):

| cell | `cpu.on_cpu` (RUNNABLE) | `commit.wal_flush` | `app.lock_wait` | `io.page_read` | `sysio.checkpoint` | `sysio.wal_write` |
|---|---|---|---|---|---|---|
| C01 A | 11,836 (58 %) | 5,788 (28 %) | 1,735 (8.5 %) | 451 (2.2 %) | 202 (1.0 %) | 1 |
| C01 B | 11,190 (55 %) | 6,008 (30 %) | 1,827 (9.0 %) | 434 (2.1 %) | 192 (0.9 %) | 0 |
| C02 A | 2,805 (14 %) | 2,980 (15 %) | 14,199 (71 %) | 16 (0.1 %) | 48 (0.2 %) | 0 |
| C02 B | 2,778 (14 %) | 3,077 (15 %) | 14,196 (70 %) | 19 (0.1 %) | 52 (0.3 %) | 0 |

`sys.wait_stats` (exact cumulative counters, per-task time summed across
tasks, over the collector's whole window of 150 s including ramp-up),
`idle.background` left out, in seconds:

| cell | `cpu.on_cpu` | `sched.run_queue` | `app.lock_wait` | `io.page_read` | `commit.wal_flush` | `sysio.checkpoint` |
|---|---|---|---|---|---|---|
| C01 A | 1,198 | 406 | 251 | 133 | 99 | 26 |
| C01 B | 1,231 | 485 | 282 | 104 | 102 | 27 |
| C02 A | 690 | 76 | 2,121 | 0.4 | 34 | 4.0 |
| C02 B | 688 | 70 | 2,119 | 1.1 | 34 | 3.9 |

- **C02 is bound by the row-lock wait, not by CPU or the log.** `app.lock_wait`
  is 70 % of ASH samples and 2,120 task-seconds of wait against 690 s of CPU,
  with the server at 4.2 to 4.3 of 8 cores busy. One warehouse and 10
  districts serialise NewOrder and Payment on a few rows, so 16 terminals
  queue; this is the cell's limit, and it is equal in A and B (2,121 s vs
  2,119 s, 932,856 vs 923,750 waits).
- **C01 is bound by CPU and the run queue**: 6.1 to 7.0 cores busy of 8,
  `sched.run_queue` 406 to 485 s, and a 2.7 GB file in a 1 GiB pool (about
  1.6 to 1.8 million `io.page_read` waits, 104 to 133 s). The log is on tmpfs,
  so `commit.wal_flush` here is the group-commit wait for the reactor's flush
  cycle, not a device sync (99 to 102 s of task time, 28 to 30 % of ASH
  samples); it is not a durability figure and is not set beside a `DEV-GATED`
  one.
- The wait that composes a transaction's latency is, by cell: C02 lock wait
  (about 70 %) then commit and CPU (about 15 % each); C01 CPU and run queue
  (about 55 %), commit (about 30 %), lock (about 9 %). The client and socket
  round trip is not in either table: the server does not see it. The driver's
  own CPU an operation was 34 to 35 µs in every cell (`client_cpu_us_per_tx`).
- Template path counters are the same in both arms to within the rep spread
  (C02 `calls` 563,553 to 584,250 across all six; `explicit_fallback` 27,612 to
  28,331; `delivery_lost_race` 0 in every cell): B did not move the share of
  statements that fall back from a template's kept compile.

## What changed between the arms, and what the workload reaches

1. **`ParseBoundValue`, every WHERE comparison's value, folded at parse.**
   Reached by every compared value the engine parses. Here: the 101 templates
   register once (their bodies' parse and bind are outside the measured
   window), and the other three transaction types (Delivery, OrderStatus,
   StockLevel) go to the server as client statements whose parse is kept for a
   named statement. The measured server CPU an operation is 1,285 to 1,324 µs
   (C01, reps 1 and 2) and 550 to 560 µs (C02, reps 1 and 2) in both arms
   within 2.4 %; a fold-at-parse cost that mattered would show in C02, where
   the CPU is not the bound and any extra CPU would show as CPU/tx rather
   than throughput. It reads 1.003, 0.993 and 1.006 there.
2. **`RunLockingRead` `ORDER BY ... LIMIT` first-rows walk.** The driver's
   `SELECT ... FOR UPDATE` (`tmpl.rs:126`, `WHERE no_key = $ok`) is a keyed
   point read, which does not take the new walk; nothing in the driver issues
   `ORDER BY <key> LIMIT n FOR UPDATE`. This part of the change is not
   exercised by this measurement and says nothing about it.
3. **Template `OPTIONAL` skips and the `SUM` carriage.** The archive's
   templates (`NewOrder`, `Payment`) use neither, and Delivery is not a
   template in mode `mixed` (`covered: ['new_order', 'payment']`,
   `harness/oltpc/src/tmpl.rs`). Not exercised. The whole-Delivery `CALL`
   (H3, H4) is the archive driver's own next commit and is not measured at
   this close (`instructions/v3.6.0/raft-marks-2026-12-09.md` §2).

So the measurement answers its question for what it reaches: the new parse
production, and every statement's unchanged execution path, cost the closing
commit no resolvable throughput, p50 or p99 on C01 or C02 in `templates
mixed`. It cannot speak for the first-rows walk or the new template forms.

**Insight.** C02 at `DEV-TMPFS` is lock-wait bound (70 % of ASH samples are
`app.lock_wait` with the CPU at 4.3 of 8 cores), so a CPU change would
surface as CPU/tx, not as throughput, and CPU/tx is flat; it is the better
witness for a fixed per-statement cost like the parse fold, and it reads
within 0.7 %. C01 is CPU-bound, which would make it the better witness for
throughput, but its 12 % to 25 % spread gives it no resolution for a change
this size. A close that needed C01's resolution would want 10-minute windows
and 5 or more reps (the archive's own 120 s + 600 s, 3 reps, which this close
cut), or a smaller C01 that fits the pool.

## What was cut, and the budget

- **Window**: 30 s ramp-up + 90 s, not the archive's 120 s + 600 s; 3 reps a
  cell, not more. The budget was 80 minutes for the close including builds;
  the work ran 17:57 to 18:31 UTC of build and measurement, about 40 minutes,
  plus the reading of the archive before it. **The cut is the reason C01 is
  unresolved**, not a cell that approached a limit unseen: C02 reached the
  lock-wait limit and C01 the CPU limit (6 to 7 of 8 cores).
- **Not measured**: `strict` and `relaxed` (the method is the log on tmpfs,
  which makes `durability` a CPU question only; the archive's config is
  `group`), the whole-Delivery `CALL` (H3, H4, the archive's), other core
  counts, and PostgreSQL (the floor, rule 4: no twin was run for this
  shape).
- **A mistake in the harness, fixed in-run**: the first `sys.ash` query used
  `GROUP BY` (a catalog view in that form is refused: "a catalog view in this
  query form is not supported"), which stopped the run after C01-A rep 3's
  driver window. That cell was re-run in full from a fresh base copy (the
  failed directory is not in the archive) and reps 3 of the other three cells
  followed; reps 1 and 2 were not affected, and no cell's number is a mix of
  the two attempts.
- **Tests**: the milestone's own suite is the stage gates' (not re-run at the
  close by this measurement). Here `oltpc check` (TPC-C conditions 1 to 4)
  passed after all 12 cells, so no cell measured a workload that lost
  writes.

## How to re-run

`bench/docs/README.md` carries the archive-independent drivers; this one is
the archive's. The commands: `run.py load` (arm A's binary, `wal_dir` on
`/dev/shm`), then `run.py run` (arms alternate AB, BA, AB; `--start 3`
resumes at rep 3), from `archive/tmpl-aa-001-close-v3.6.24-10-g76921a8c9/run.py`,
which reads `configs/KDS-0029.json` and `harness/oltpc` of `db-perf-archive`
(`01a29ad`) for parameters and the driver, and expects the two binaries as
`bin/kds_server_A` and `bin/kds_server_B` and `bin/oltpc` under
`~/bench-runs/tmpl-aa-001-close/`.
