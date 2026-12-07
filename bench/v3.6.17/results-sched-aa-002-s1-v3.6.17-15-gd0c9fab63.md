# SCHED-AA-002-S1 - the pump: a writer that flushes the ring and asks itself after every pass, against arm B, in alternating windows of one gated rep

[measured] **H2's throughput clause is read as refuted (R8 not met, below):
the self-asking writer restores the device syncs and loses throughput
against arm B.** Arm `B+flushask` (covered cores kicked;
after every pass the writer tries a flush of the instance's ring and asks
itself for the flushed point) against arm B (covered cores kicked, nothing
beside), one gated rep, 10 blocks:
- device syncs a second: 1,839 to 2,272, `d` +21.07 %, outside ±9.57 %,
  9 of 10 blocks up;
- driver throughput: 2,617 to 2,368 tx/s, `d` -9.99 %, outside ±5.89 %,
  1 of 10 blocks up;
- parked commits a device sync: 1.34 to 0.99, `d` -29.7 %, outside.

The writer under `B+flushask` syncs almost back to back: the gap between
two syncs is 79.9 µs under B and 15.5 µs under `B+flushask`, and the
device is in a sync 96.5 % of the time against 85.3 %. Each sync then covers
fewer commits, and a commit waits longer for one: `COMMIT`'s server p50 is
+21.4 % and NewOrder's +11.3 %, both outside, 10 of 10 blocks up.

**R8 is not met by the letter**: the throughput's half-width is 5.89 %,
above 3.6 %. The `d` read (-9.99 %) is outside that spread and against the
direction H2 predicts. H2's own refutation test (`B+flushask` against B
inside a spread that resolves) is not met by the letter either. CLA reads
it as refuting H2's throughput clause:
CLA's proposal, adopted under auto gate (runner run 1796536988173), and
recorded in the order's Marks.

**What it says about M1** `[assumed]`: more device syncs a second is not
what the kicks for nothing buy. A writer that starts its next sync sooner
covers fewer commits a sync and loses throughput. SCHED-AA-002-S0's longer
writer gap under arm B is therefore not by itself the cause of KG-527's
loss (which S0 did not resolve at the head, H1).

Work order:
`instructions/v3.6.0/workorder-sched-aa-002-what-the-writers-kicks-for-nothing-carry.md`.
Raw output and the rig are in `archive/sched-aa-002-s1/`. Inside this file,
`H2`, `H3`, `H6`, `M1`, `R8` and `Q2` are the order's. **Arm labels in the
derivation's output**: the rep's windows labelled `A` ran arm B (`p5.on`)
and those labelled `B` ran `B+flushask` (`p5.on` and `ask.on`).

## Stamp

| | |
|---|---|
| Method | **`DEV-GATED`**. Q1 (a), CLA's proposal, adopted under auto gate (runner run 1796534707392) |
| Design | SCHED-AA-001-S2's design: **both arms in one binary**, alternating in 20 s windows inside the rep's measured window, in blocks of four (`ABBA`, then `BAAB`). 40 windows, 10 blocks. `d` is the mean over blocks of `B+flushask` less B, in percent of the all-window mean. The spread is the central 95 % of relabellings that keep two of each arm in each block, with the linear trend removed. **Past 7 blocks the derivation draws 200,000 relabellings, seeded** (`rig/s1_derive.py`), where S0 enumerated all 6^blocks; 6^10 is 60.5 million |
| Version | `v3.6.17-15-gd0c9fab63` on worktree `wf-sched-aa-002`. A `git archive` copy of `d0c9fab63`, with SCHED-AA-001-S0's counter spike, SCHED-AA-001-S2's P5 spike with SCHED-AA-002-S0's H6 counter, and this stage's edits (`rig/apply_s1.py`, `rig/sched_aa_p5.hpp`). Binary `kds_server-s1`, sha256 `eeeff326…`, built `Release` in `~/bench-runs/sched-aa-002/s1/`. The worktree's engine code was not modified. The harness's `raw/rep1/version.txt` reads `0dc3059d0`, its own checkout's commit, not the binary's: `raw/build.progress` and the sha name the build's source |
| Config | `KDS-0019` (db-perf-archive), as S0: C02, 1 warehouse, 20 sessions on 8 cores, `cores = 8`, `reactor_cpus = 0-7`, `durability = group`, `disk_queue = ring`, `checkpoint_interval_ms = 5000`, `buffer_pool_frames = 131072`, port 15629, the binary replaced through `--binary` |
| Host | ICR-01, `scx_bpfland -m auto`, governor `performance`. Server on CPUs 0-7, driver on 8-11, collector on 12, sidecar pinned to CPU 13. NVMe, xfs |
| Gate | 90 s idle, then the lone-syncer probe; admission at 73,332. Try 1 read 81,372 at 06:09:45 UTC |
| Lock | `mlock measure` 06:08:09 to 06:24:30 UTC, no wait. Build under `mlock build` 06:06:04 to 06:06:41 UTC (37 s), no wait |
| Harness | db-perf-archive run `20261206-010945-smoke`, `--rampup 40 --measure 800`, harness exit 0, NOPM 67,671, 58 serialization aborts, 0 failed; the four consistency checks pass |
| ASH | `SET ASH INTERVAL_MS 100` at `measure_start`; `sys.ash` read at the end and split by arm (§4); 0 dropped |
| Watch | 60 s watchdog over the rep (`raw/watchdog-rep1.log`); no stall |
| Budget | **17.0 of the stage's 25 minutes**: build 37 s, the rep with its gate 981 s. No lock wait. Not run: `B+flushask` against A (H2's second leg; the rep ran B against `B+flushask` only, and H2's "above B" already fails). Cut: `A+ask` (H3; its condition, H2 holding, is not met) and `B+pin`: the 8 minutes left cannot hold a gated rep at a block count that reads anything |

## 1. The arm

`B+flushask` (order §2), in `rig/apply_s1.py` and `rig/sched_aa_p5.hpp`:

- After a pass whose sync succeeded, and after its kick round, the writer
  calls `WalStream::TryFlush`. A held latch or a flush already in flight is
  answered busy and not waited on.
- It then reads `flushed_lsn()`. Where that is above the mark it just
  published, it calls `RequestSync` on itself, so its next pass starts
  without waiting for a reactor's ask.
- The snapshot rule holds: every byte below `flushed_lsn()` was written
  before the read, as in `WalManager::RequestSyncNowMaybeTried`.
- The arm is the presence of a second flag file (`ask.on`), looked for
  once every 64 passes. Arm B's flag (`p5.on`) stayed present for the whole
  measured window.

What the arm did, over the rep (`sys.meta`, `spk_p5_ask_*`):

| | |
|---|---|
| self-ask passes | 908,744 (2,221 a second in its windows) |
| of them, the writer asked itself | 866,793 (95.4 %) |
| bytes asked beyond the published mark, a move | 11,852 on average |
| busy flushes | 100,993 (11.1 %) |
| failed (stopped stream) | 0 |
| passes in arm B's windows | 397 in 400 s: the up-to-64-pass lag after each switch |
| switches | 29, as expected |

## 2. The readings, arm B against `B+flushask`

| quantity | B | `B+flushask` | `d` | spread (95 %) | | blocks up |
|---|---|---|---|---|---|---|
| driver throughput, tx/s | 2,616.9 | 2,367.8 | -9.99 % | ±5.89 % | **outside** | 1 of 10 |
| server tx/s (NewOrder + Payment + COMMIT) | 2,603.2 | 2,310.7 | -11.91 % | ±6.87 % | **outside** | 1 of 10 |
| device syncs a second | 1,839.3 | 2,272.4 | +21.07 % | ±9.57 % | **outside** | 9 of 10 |
| a device sync, µs | 466.4 | 436.6 | -6.60 % | ±6.81 % | inside | 1 of 10 |
| gap between two syncs, µs | 79.9 | 15.5 | -134.9 % | ±48.9 % | **outside** | 0 of 10 |
| device sync duty | 0.853 | 0.965 | +12.31 % | ±4.48 % | **outside** | 10 of 10 |
| parked commits a device sync | 1.339 | 0.993 | -29.69 % | ±10.82 % | **outside** | 0 of 10 |
| parked commits a second | 2,459.3 | 2,231.2 | -9.73 % | ±5.64 % | **outside** | 1 of 10 |
| w3 sync wait, µs | 2,266.6 | 2,777.5 | +20.26 % | ±11.11 % | **outside** | 9 of 10 |
| w5 resume, µs | 135.0 | 141.9 | +5.03 % | ±4.97 % | **outside** | 8 of 10 |
| w1 to w5, µs | 3,889.2 | 4,620.2 | +17.18 % | ±10.29 % | **outside** | 9 of 10 |
| NewOrder p50, µs (server) | 1,790.4 | 2,004.1 | +11.26 % | ±4.50 % | **outside** | 10 of 10 |
| NewOrder p99, µs (server) | 29,637 | 33,371 | +11.85 % | ±13.15 % | inside | 6 of 10 |
| Payment p50, µs (server) | 3,401.3 | 3,451.3 | +1.46 % | ±2.54 % | inside | 7 of 10 |
| Payment p99, µs (server) | 37,114 | 39,909 | +7.26 % | ±14.01 % | inside | 4 of 10 |
| COMMIT p50, µs (server) | 179.7 | 222.9 | +21.44 % | ±8.66 % | **outside** | 10 of 10 |
| COMMIT p99, µs (server) | 41,495 | 42,058 | +1.35 % | ±17.71 % | inside | 4 of 10 |
| lock wait mean, µs | 999.3 | 1,072.0 | +7.02 % | ±4.41 % | **outside** | 9 of 10 |
| server CPU, cores | 2.928 | 2.788 | -4.89 % | ±5.23 % | inside | 2 of 10 |
| server CPU a transaction, µs | 1,129.6 | 1,217.0 | +7.44 % | ±5.57 % | **outside** | 10 of 10 |
| writer thread CPU, cores | 0.013 | 0.016 | +17.46 % | ±9.27 % | **outside** | 8 of 10 |
| reactor CPUs' idle entries a second | 107,527 | 101,515 | -5.75 % | ±4.45 % | **outside** | 2 of 10 |
| C2_ACPI share of idle entries | 0.078 | 0.084 | +7.45 % | ±5.39 % | **outside** | 9 of 10 |
| durable resumes after a timeout-ended block, /s | 9.41 | 9.25 | -1.77 % | ±15.23 % | inside | 5 of 10 |

The gap's `d` is beyond -100 % because `d` is in percent of the all-window
mean; the arm means are the reading. Server CPU is reported, never a bar
(`bench/README.md`). The driver's percentiles are the rep's, both arms
together: NewOrder p50 3.18 ms and p99 36.8 ms, Payment 3.62 and 37.5 ms.

**Reading** `[assumed]` where not a figure:
- The pump works as built: the writer's next sync starts 15.5 µs after the
  last ends, and syncs a second rise 21 %.
- A commit still waits longer. Each sync covers 0.99 parked commits against
  1.34, so a commit that misses a sync waits for one that is already
  running, and `w3` (the wait for the sync) grows 20 %.
- At S0, arm B against arm A read a longer writer gap in all 11 blocks
  and, in rep2 only, fewer syncs a second; the throughput did not resolve
  (H1). This stage shows that making the gap short, in this way, costs
  throughput against B. What the kicks for nothing provide is therefore not "more
  syncs sooner"; whether it is a larger batch a sync, the reactor's own
  timing or M2/M3 is not read here.
- The lock wait (+7.0 %) and the per-transaction CPU (+7.4 %) are outside
  too. A longer commit wait holds rows longer.

## 3. H6 and the `no_round` waits

H6's counter, the windows split by arm (`h6_by_label`):

| | B | `B+flushask` |
|---|---|---|
| durable resumes after a timeout-ended block | 4,172 | 4,085 |
| covering round ended after the block | 3,221 | 3,142 |
| covering round ended before the block | 16 | 15 |
| **lost kicks** | **0** | **0** |
| `no_round` | 907 | 897 |
| of them, a round recorded after the head read covers it | 19 | 48 |
| the writer's published mark covers it, no round yet | 474 | 543 |
| the stream's mark alone covers it | 2 | 0 |
| none covers it at the leave | 412 | 306 |

**H6 holds again**: 0 lost kicks over 8,257 timeout-ended durable resumes.

S0 left the `no_round` waits open. This stage's breakdown:
- Over half (474 of 907 and 543 of 897) are a wait that became durable in the window
  between the writer's publish and the round's record, which comes after
  the kick loop. That is the counter's own blind spot, not a missed kick.
- **412 and 306 are covered by no mark read at the leave.** A durable wait
  that ends with none of the three marks above its LSN is unexplained.
  Candidates `[assumed]`: the LSN the spike books (`spike_lsn_`) is not the
  one the wait's `IsDurable` tests, or the wait ended for another reason (a
  failure answer, a cancel). Unread; the spike's breakdown cannot tell.

The breakdown's limits, from the review (§5): it reads the marks at the
leave, after the wake, so a mark that moved in between takes the booking;
and `nr_late_round` tests the round's recorded mark, which is the higher
of the writer's and the stream's, so a wait the stream alone covered can
book as `nr_late_round`. Both bend the split between the first three
rows. Neither touches the "none" row: no mark covered those waits.

## 4. Waits (ASH and `sys.wait_stats`), by arm

`sys.ash` at 100 ms: 150,107 rows, 743 outside the measured window, 0
dropped; 74,700 samples in B's windows and 74,664 in `B+flushask`'s.

| state, event (sessions) | B | `B+flushask` |
|---|---|---|
| WAITING `commit.wal_flush` | 42,451 | 44,953 |
| WAITING `app.lock_wait` | 22,209 | 20,022 |
| RUNNABLE `cpu.on_cpu` | 9,073 | 8,675 |
| WAITING `io.page_read` | 100 | 106 |

Background: `sysio.wal_write` 425 against 475, `sysio.checkpoint` 342
against 319.

`sys.wait_stats` over each arm's 400 s:

| event | B count | B total s | `B+flushask` count | `B+flushask` total s |
|---|---|---|---|---|
| `commit.wal_flush` | 983,342 | 3,804.7 | 892,509 | 4,051.9 |
| `app.lock_wait` | 2,184,540 | 2,170.6 | 1,830,553 | 1,950.5 |
| `cpu.on_cpu` | - | 990.2 | - | 911.2 |
| `sched.run_queue` | 13,483,793 | 222.2 | 12,566,810 | 212.3 |
| `sysio.wal_write` | 5,787 | 43.1 | 5,554 | 46.7 |

The commit wait takes more of the sessions' time under `B+flushask` (6.5 %
more total with 9.2 % fewer waits), and the lock waits fewer.
`commit.wal_flush` is the largest session state in both arms (56.8 % and
60.2 % of samples).

## 5. Review

`critics-developer`, one pass over the spike, run while the rep's gate idled:

1. **Fixed in the rig, after the rep: a one-core instance.** With
   `cores = 1` the stream is unshared and has no latch. A flush from the
   writer's thread would then race the reactor's appends on the ring.
   `rig/apply_s1.py` now sets the flush hook only on a shared stream.
   **The measured binary was built before this fix.** At `cores = 8`, the
   cell measured, the stream is shared and the fixed condition is always
   true, so the reading is unaffected. The archived script is the fixed
   form, and it does not reproduce the measured binary byte for byte.
2. On a shared stream the writer's tried flush and its ask are safe:
   - it holds no lock when it calls `TryFlush`;
   - fail-stop comes before the claim is released;
   - `flushed_lsn()` is published only after the write.
   A failure in the writer's own flush is only counted (`ask_failed`: 0
   over the rep).
3. No livelock. A stop or a reclaim waits at most one sync and one flush.
   The arm keeps the device busy by design, which is the 96.5 % duty in §2.
4. `no_round`'s breakdown has two biases (§3). Not rebuilt in the stage;
   stated.
5. H6's counters are indexed by the P5 flag alone, which is on in both
   arms. The by-arm split here comes from the sidecar's per-window reads.

**Rejected:**
- Merge `PollAsk` with `PollMode`, and derive `passes` from the other
  counters. The header is an unlanded spike, the binary was already built,
  and neither cut changes a reading.

## 6. What this leaves the order

- **H2**: refuted in its throughput clause (the headline; R8's letter not met, CLA's
  reading adopted under auto gate).
- **H3** (`A+ask`): not run. Q3 (a) runs it only where H2 holds.
- **Q2**: S1 refutes H2, so Q2's mark gives (a): `B+shallow` and `B+eevdf`
  run, from a launcher the operator approves. Auto gate grants no
  privilege (R4), and no launcher exists in this run, so **S2 stays not
  opened**. M2 and M3 are unread.
- **`B+pin`**: cut by the budget.
- **H2 against A**: not run (Stamp, Budget).
- **The loss's cause (KG-527)** is still not read. The pump half of M1, as
  built here, is read as ruled out under the same unresolved spread (R8).
