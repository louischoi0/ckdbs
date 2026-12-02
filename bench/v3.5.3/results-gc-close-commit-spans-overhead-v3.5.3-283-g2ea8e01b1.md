# GC close: the commit spans' cost - base against GC's change, scenario 5, `group`, 4 cores and 1 core

Measured 2026-12-02 13:09 to 13:17 (KST), and a reversed pair 13:21 to
13:23 (KST), on `wf-gc`, for
`instructions/v3.2.0/workorder-gc-commit-wait-outside-the-sync.md` GC-S6.
**A** is `e6205c898` (`v3.5.3-280-ge6205c898`, the commit GC opened from),
**B** is `2ea8e01b1` (`v3.5.3-283-g2ea8e01b1`), the last commit of GC that
changes the server; what GC committed after it is comments, tests and
documents, and the merge of `origin/dev` that follows brought DY-S1, which
is not GC's and is in neither arm.

## Stamp

- **Binaries**: both arms `Release` with frame pointers, the flags of
  `archive/gc/build.sh`; A from a `git archive` copy of `e6205c898`
  (`kds_server` `3d83d36b4001d357...`), B the binary of GC-S2's second pass
  (`b7ed539075c8d134...`); one eqbench for both (`cda601dd8c6d539d...`,
  `tools/eqbench` is unchanged by GC).
- **Host, placement, device, cell**: as GC-S2's file
  (`results-gc-s2-commit-wait-by-span-v3.5.3-283-g2ea8e01b1.md`): server
  on CPUs `0..cores-1`, harness on 16-23, xfs on `/dev/mapper/fedora-root`
  under `~/bench-runs/wf-gc/close/`, 8 warehouses, 32 terminals, 10 s
  warm-up, 30 s mix, `ash_interval_ms = 100`.
- **Order**: A, B, A, B at 4 cores, then A, B at 1 core; one hold of the
  measure lock, **waited for 522 s**, 440 s of cells. **Then the order
  reversed, B, A at 4 cores** (`c4-t32-b3`, `c4-t32-a3`; `run2.sh`), a
  second hold of the measure lock, waited for 0 s, 125 s of cells: run by
  the session that took the close over, to ask whether the 4-core
  difference of the first two pairs follows the binary or the order. Its
  first attempt at `c4-t32-b3` was cut about 40 s in when that session ended,
  nothing of it kept, and the pair was run again whole.
- **The host was not level across the first six cells**: the load average
  at each cell's start fell 10.28, 6.03, 4.27, 3.34, 2.64, 2.62 (each
  `host.txt`; no compiler ran - the process each lists is another session
  waiting for the build lock). The first pair is the most affected. The
  reversed pair started at 1.55 and 2.70.
- **The two arms were not sampled alike.** `gcsample.py` asks
  `sys.commit_wait_spans` once a second; A has no such view, so in every A
  cell that query is refused and logged at `warn` (63 to 75 lines a cell,
  `serverlog.other`) and the sampler keeps nothing of A - **an A cell's
  device syncs a second are not recorded**. What one refused statement and
  one log line a second cost A is not measured; it is in A's figures.
- **Cut** (the run's 80 minutes; the milestone stands at about 78 with the
  reversed pair): three pairs at 4 cores and one at 1 core, no A/A pair, no
  8-core row, no `strict` or `relaxed` cell. **The floor is not measured
  here by an A/A pair**; GC-S2 saw two runs of one shape differ by 32 to
  40 %, and in this run the cells of one binary at 4 cores differ by 96 %
  (A: 1,480 to 2,895 an operation a second) and 50 % (B: 2,317 to 3,467).

## Result

**No cell shows the spans costing anything, above what the run can
resolve**: B is not slower than A in rate or p50 in any pair, and server
CPU an operation moved -6.5 to +0.7 % between the arms of a pair - so a
cost under about 7 % of it is not excluded by measurement.

| cell | rate | p0 | p25 | p50 | p95 | p99 | max | server CPU an operation | failed | commit.wal_flush an operation | sched.run_queue an operation | app.lock_wait an operation |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| c4-t32-a1 | 1,480 tps | 0.13 ms | 2.75 ms | 11.04 ms | 44.50 ms | 221.35 ms | 2,140.56 ms | 600 µs | 0 failed | 17,257 µs | 749 µs | 797 µs |
| c4-t32-b1 | 2,317 tps | 0.10 ms | 1.90 ms | 4.71 ms | 27.40 ms | 123.69 ms | 1,515.05 ms | 561 µs | 0 failed | 9,435 µs | 812 µs | 810 µs |
| c4-t32-a2 | 1,765 tps | 0.11 ms | 2.59 ms | 11.36 ms | 42.44 ms | 138.02 ms | 1,634.03 ms | 575 µs | 0 failed | 13,661 µs | 796 µs | 790 µs |
| c4-t32-b2 | 2,481 tps | 0.10 ms | 1.89 ms | 4.60 ms | 23.25 ms | 116.62 ms | 1,459.82 ms | 579 µs | 0 failed | 8,290 µs | 827 µs | 844 µs |
| c4-t32-b3 | 3,467 tps | 0.10 ms | 1.75 ms | 3.93 ms | 17.98 ms | 78.63 ms | 1,058.24 ms | 342 µs | 0 failed | 6,581 µs | 669 µs | 472 µs |
| c4-t32-a3 | 2,895 tps | 0.11 ms | 1.78 ms | 4.17 ms | 20.90 ms | 64.08 ms | 699.00 ms | 349 µs | 0 failed | 8,387 µs | 664 µs | 469 µs |
| c1-t32-a1 | 2,241 tps | 0.63 ms | 6.72 ms | 7.98 ms | 21.88 ms | 50.42 ms | 713.73 ms | 214 µs | 0 failed | 11,174 µs | 1,137 µs | 353 µs |
| c1-t32-b1 | 2,307 tps | 0.50 ms | 6.65 ms | 7.93 ms | 21.95 ms | 71.80 ms | 604.46 ms | 212 µs | 0 failed | 10,531 µs | 1,131 µs | 401 µs |

| pair | rate B over A | p50 | server CPU an operation | `commit.wal_flush` an operation |
|---|---|---|---|---|
| 4 cores, pair 1 | +57 % | 11.04 -> 4.71 ms | 600 -> 561 µs (-6.5 %) | 17,257 -> 9,435 µs (-45 %) |
| 4 cores, pair 2 | +41 % | 11.36 -> 4.60 ms | 575 -> 579 µs (+0.7 %) | 13,661 -> 8,290 µs (-39 %) |
| 4 cores, pair 3 (B run first) | +20 % | 4.17 -> 3.93 ms | 349 -> 342 µs (-2.0 %) | 8,387 -> 6,581 µs (-22 %) |
| 1 core | +2.9 % | 7.98 -> 7.93 ms | 214 -> 212 µs (-0.9 %) | 11,174 -> 10,531 µs (-5.8 %) |

- **Server CPU an operation does not move beyond the run's resolution**:
  -6.5 %, +0.7 %, -2.0 % and -0.9 %. The figure itself moves with the
  host - B reads 579 µs and 342 µs, A 575 µs and 349 µs, across pairs -
  so one run a cell resolves no difference under the widest pair's 7 %.
  That is the statistics' own cost as far as this run can see it (GC-R10);
  counted from the source it is two clock reads and a ring read or two a
  parked commit, two clock reads and a note a device write or sync.
- **One core pays nothing** (GC-R7): rate, p50 and CPU within 3 %; p99
  50.42 against 71.80 ms on one run each, undetermined.
- **At 4 cores B is 57, 41 and 20 % faster than A and its commit wait 45,
  39 and 22 % shorter, in all three pairs. The cause is not
  established, and GC is not credited with it.**
  - *It is not the order alone.* The first two pairs ran A first while
    the host's load fell, which favours B; pair 3 ran B first while the
    load rose from 1.55 to 2.70, which favours A, and B is still ahead -
    by 20 % where the first two pairs gave 57 and 41 %.
  - *It is inside what one binary does from cell to cell.* A's three cells
    span 1,480 to 2,895 and B's 2,317 to 3,467: the same binary differs
    from itself by more than the arms differ in any pair, and the sign
    alone, three of three, is one chance in four with no difference at
    all.
  - *B's own rate follows the device.* Of the 27 sampled seconds B's cells
    had 17, 13 and 11 with under 1,000 device syncs, and ran 2,317, 2,481
    and 3,467 (`gcsumm.py`'s slow-seconds table; a sync 1,203, 938 and
    852 µs on the mean). What the device did under A's cells is not
    recorded (Stamp), so the arms cannot be set beside each other by
    regime.
  - *The source gives it no mechanism.* The diff of `e6205c898` to
    `2ea8e01b1` under `src/wal/` and the dispatcher's park was read again
    at the close for exactly this: a device write and a device sync are
    made by the same calls in the same order, each watermark is published
    by the same statement after the same call returned, and what is added
    is clock reads, relaxed stores and one note inside the sync gate after
    the device answered. The writer's sync goes through
    `WalStream::SyncDevice(publishing)` as it went through
    `SyncDevice()`; the argument is read for the note alone. The rest
    of the server's diff (`wait_state.hpp`, `contention.hpp`,
    `sys_views.cpp`, the stream's two 512 KiB rings) changes layouts and
    adds views, and no run here separates a layout effect.
  - *The arms were not sampled alike* (Stamp): A carries one refused
    statement and one `warn` line a second that B does not.
  An A, A, B, B set on a level host with the sampler off in both arms
  would settle it; it is not run here (the budget), and nothing in GC
  waits for it.
- B's spans in these cells read as GC-S2's in their two large parts:
  `w3_sync_wait` 55 to 59 % and `w4_sync` 40 to 42 % at 4 cores, 42.5 and
  56.4 % at one core; 87 to 91 % of the commits waited through exactly two
  device syncs at 4 cores; no commit unattributed. **One span does not
  read as GC-S2's**: `w2_flush` is 79 µs and 102 µs a commit (0.8 and
  1.3 %) in pairs 1 and 2, 40 to 100 times GC-S2's 1 to 2 µs, with the
  flush's wait-outs at 284 µs and 264 µs each where GC-S2 and pair 3 read
  1 to 4 µs - a thread spinning behind another's device write on the
  busier host. It is at most 1.3 % against GC-R1's 10 %, and it is 1 µs in the
  reversed pair.

## Waits (last run)

Every cell is one run; `c4-t32-b3`, `c4-t32-a3`, `c1-t32-a1` and
`c1-t32-b1` are each arm's last. `sys.ash` at 10 Hz over the timed window
and eqbench's exact `sys.wait_stats` deltas an operation.

| cell | window | ASH samples (late) | by class | top events | commit.wal_flush by core | exact, an operation: commit.wal_flush, sched.run_queue, app.lock_wait |
|---|---|---|---|---|---|---|
| c4-t32-a1 | 28 s | 8,879 samples (228 late) | Commit 81 %, CPU 14 %, Application 4 %, System I/O 1 % | commit.wal_flush 81 %, cpu.on_cpu 14 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 21 %, 1: 21 %, 2: 20 %, 3: 18 % | 17,257 µs, 749 µs, 797 µs |
| c4-t32-b1 | 28 s | 8,722 samples (167 late) | Commit 68 %, CPU 24 %, Application 6 %, System I/O 1 % | commit.wal_flush 68 %, cpu.on_cpu 24 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 15 %, 1: 16 %, 2: 18 %, 3: 19 % | 9,435 µs, 812 µs, 810 µs |
| c4-t32-a2 | 28 s | 8,945 samples (130 late) | Commit 79 %, CPU 16 %, Application 4 %, System I/O 1 % | commit.wal_flush 79 %, cpu.on_cpu 16 %, app.lock_wait 4 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 22 %, 2: 19 %, 3: 21 % | 13,661 µs, 796 µs, 790 µs |
| c4-t32-b2 | 28 s | 8,668 samples (183 late) | Commit 69 %, CPU 24 %, Application 6 %, System I/O 1 % | commit.wal_flush 69 %, cpu.on_cpu 24 %, app.lock_wait 6 %, sysio.wal_write 0 %, sysio.checkpoint 0 % | 0: 16 %, 1: 18 %, 2: 18 %, 3: 17 % | 8,290 µs, 827 µs, 844 µs |
| c4-t32-b3 | 28 s | 8,583 samples (0 late) | Commit 74 %, CPU 19 %, Application 6 %, System I/O 1 % | commit.wal_flush 74 %, cpu.on_cpu 19 %, app.lock_wait 6 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 18 %, 1: 20 %, 2: 17 %, 3: 18 % | 6,581 µs, 669 µs, 472 µs |
| c4-t32-a3 | 28 s | 8,629 samples (28 late) | Commit 76 %, CPU 18 %, Application 5 %, System I/O 1 % | commit.wal_flush 76 %, cpu.on_cpu 18 %, app.lock_wait 5 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 19 %, 1: 17 %, 2: 20 %, 3: 20 % | 8,387 µs, 664 µs, 469 µs |
| c1-t32-a1 | 28 s | 8,934 samples (32 late) | Commit 80 %, CPU 16 %, Application 3 %, System I/O 1 % | commit.wal_flush 80 %, cpu.on_cpu 16 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 80 % | 11,174 µs, 1,137 µs, 353 µs |
| c1-t32-b1 | 28 s | 8,875 samples (65 late) | Commit 77 %, CPU 18 %, Application 3 %, System I/O 2 % | commit.wal_flush 77 %, cpu.on_cpu 18 %, app.lock_wait 3 %, sysio.wal_write 1 %, sysio.checkpoint 0 % | 0: 77 % | 10,531 µs, 1,131 µs, 401 µs |

`commit.wal_flush` is 79 to 81 % of A's sampled states and 68 to 69 % of
B's at 4 cores in the first two pairs (`cpu.on_cpu` 14 to 16 % against
24 %), **76 against 74 % in the reversed pair** (`cpu.on_cpu` 18 against
19 %), 80 against 77 % at one core; `app.lock_wait` 3 to 6 %,
`sysio.wal_write` 0 to 2 %. In the last runs, then, the two arms' sessions
spend their time alike: three quarters of the sampled states are the
commit's wait in either.

## What it means for the engine

The span log is cheap enough to stay on: no cost of it is seen above the
run's resolution - server CPU an operation moved -6.5 to +0.7 % between
the arms of a pair, at one core or at four, so a cost under about 7 % is
not excluded by measurement, and what the source adds is a few clock reads
and a ring note a commit, a write and a sync. What the run cannot
say is why the base binary's commits waited longer at 4 cores in all three
pairs - by half in the two pairs on a loaded host, by a fifth with the
order reversed on a level one. One binary's own cells differ by more than
that, B's rate follows how many of its seconds the device spent in its
slow regime, and A's seconds were not recorded; until a level A/A/B/B with
both arms sampled alike says, the difference is a question about this run
and not a property of GC's change. It is the same fact GC-S2 found from
the other side: at this shape the rate is the device's sync, and a cell
measures the device's minute as much as the binary.
