# ET-S0: the opening binary's strict commit flush, and the live segments it syncs

**One line.** At `7a4b1a50a` (`v3.5.1-97-g7a4b1a50a`), scenario 5's strict
`payment` commit reads **355.6 us of `commit.wal_flush`** (the engine's own
counter) on the one quiet run, one sync per commit, **5 `fdatasync` calls a
sync at 5 live segments**; its traced syncs cost a median 150 / 196 / 258 /
325 / 411 us at 1 / 2 / 3 / 4 / 5 segments, about 65 us a segment. This is
the OLD ET-S2 is read against. The EQ-S2 premise (breadth, not count, not a
wait) reproduces on this binary; the one-segment control is reached only from
the trace of the mix and delivery windows, not from a payment window.

Measured by `ck-tester` in worktree `et-sync-only-what-was-written`. No engine code changed; the test suite was not executed.

## Stamp

| Field | Value |
|---|---|
| Date and time | 2026-11-29, 03:31 to 03:38 UTC (untraced runs u1 to u6, then the `strace -T` run, then the `strace -c` run; the order was u1 u2 u3, st, sc, u4 u5 u6) |
| Branch, commit | `worktree-et-sync-only-what-was-written`, `7a4b1a50a` = `v3.5.1-97-g7a4b1a50a`; tree dirty by three `instructions/v3.2.0/` documents only (`raft-marks-2026-11-29.md`, `workorder-dy-...`, `workorder-et-...`); no build input differs |
| Binary | `kds_old`, Release `kds_server` built from this worktree at `7a4b1a50a`, run from `~/bench-runs/et/bin/`; `sha256` `6df912e560e6544478d635a81fc744861e4b20865ee38dba0e45c3fbd167c1f6`; source binary mtime 2026-11-29 03:30:05 UTC, after the commit's 2026-11-29 01:27:56 UTC, so the binary is at HEAD |
| Harness | `eqbench` copied from EQ-S2's run (`sha256` `ef254aa0fc88aac8f1ad592270d0fdc86cf4d440f9cca13970c0bd6e8ea3ff50`, the hash EQ-S2 recorded); `git diff 7328873d0 HEAD -- tools/eqbench` is empty. Scenario 5, `terminals=1`, `alone=2000`, `seconds=20`, seed 1 |
| KDS configuration | `cores = 1`, `durability = strict`, `buffer_pool_frames = 65536`, fresh server and data file per run; server on CPUs 0 to 7, harness on 8 to 23 |
| Device | `/dev/mapper/fedora-root`, xfs (`df -T`), data file and WAL under `~/bench-runs/et/s0/`, never tmpfs |
| Build type | Release |
| Quiet | `pgrep cc1plus` empty at the start; load average 1.1 to 1.8 for u1 to u3, st, sc; **8.2 at the end of u6**. **A Debug build (-j12, all CPUs) of another session ran about 03:35 to 03:37 UTC (coordinator's notice); runs u4 (03:35:35 to 03:35:56), u5 (03:36:08 to 03:36:28) and u6 (03:36:40 to 03:37:00) fall inside it and are excluded.** u1 to u3, `st` and `sc` (03:31:59 to 03:34:59 UTC) ended before it. Other projects' processes (a firestrike `kds_server`) run on this host throughout |
| Verification | Scenario 5's consistency checks passed in all 8 runs; return code 0 |
| Comparator | EQ-S2 at `v3.5.1-86-g7328873d0` (`bench/v3.5.1/results-eq-s2-flush-attribution-v3.5.1-86-g7328873d0.md`): `payment` `commit.wal_flush` 358.5 us, 0.99 syncs a commit, 5 live segments |

## How the figures are read

`commit.wal_flush` is the harness's `events` entry of that name in each phase
of the run's JSON (the engine's wait statistic, `Commit` class, read by
`eqbench` from the server); **a phase's figure here is `total_us / ops`**
(the JSON's `breakdown.commit`, EQ/EO's figure), and `total_us / count` is
the per-flush mean. Syncs and `fdatasync` calls come from the `strace -f
--seccomp-bpf -e trace=fdatasync,fsync,pwrite64` runs (`-T -ttt -y` for per
call, `-c -w` for the table); a sync is a run of `fdatasync` on one thread
that ends when a descriptor repeats. Live segments are the `wal-0-*.log`
files in `<data>/kds.db.wal/`, polled every 10 ms and bucketed by phase
window; the traced runs confirm that count equals the `fdatasync` calls a
sync. Durations from strace are inflated; engine counters come from the
untraced runs. The driver is `~/bench-runs/et/s0/drive.py` (EQ-S2's `s2.py`
with an untraced mode and the segment poller); archived nothing, per `bench/README.md`.

## The engine's own flush, untraced

| run | load avg | `payment` `commit.wal_flush` us/commit | syncs a commit | live segment files in the window | `new-order` us/commit | state |
|---|---|---|---|---|---|---|
| u1 | 1.1 | 331.3 | 1.00 (2000 flushes / 2000) | not recorded (poller globbed the wrong directory) | 403.2 | usable, segment count unknown |
| **u2** | 1.4 | **355.6** | 1.00 | 5 | 367.6 | **quiet, headline** |
| u3 | 1.5 | 348.6 | 1.00 | 2 | 817.5 | new-order and mix doubled: host busy; payment at 2 segments not lower than at 5, see below |
| u4 | rising | 534.5 | 1.00 | 2 to 5 | 774.4 | inside the build window, excluded |
| u5 | rising | 522.6 | 1.00 | 5 | 521.9 | inside the build window, excluded |
| u6 | 8.2 | 518.0 | 1.00 | 5 | 771.0 | inside the build window, excluded |

`new-order` is 1,983 flushes in 2,000 transactions (17 business rollbacks write
nothing), 0.99 a commit, in every run. The quiet run, u2, gives the OLD for
ET-S2: **payment 355.6 us a commit (355.6 us a flush), new-order 367.6 us a
commit (370.7 a flush)**, against EQ-S2's 358.5 us for payment. The spread
of u1 and u2 (331.3 to 355.6, 7 %) is the noise floor of two comparable
runs; a delta of that size is not a finding. u4 to u6 ran inside the Debug build's window and are 46 to 50 % higher, new-order up to 2x; they are not used. **u3 contradicts a pure segment-count model**: payment at 2 files read
348.6 us, no lower than u2's at 5. The same run's new-order was 2.2x u2's, so the host was
disturbed by something other than the build (u3 ended 03:33:37 UTC, before it), but the payment figure alone does not support "about 65 us a
segment" from the engine's own counter, and one run at 2 files is not
enough to say the model holds untraced; the model's support in this file is
the traced medians below (one run) and EQ-S2's microbenchmark.

Other kinds (u2): `delivery` 101.3 us a commit (524 flushes of 2,000, 386.5 a
flush), `order-status` and `stock-level` no `commit.wal_flush` (no write, no sync of their own).

## Count: syncs and `fdatasync` calls (the `strace -T` run, `st`)

| window (strict, OLD) | commits | syncs | syncs a commit | `fdatasync` a commit | `fsync` | syncs by thread (reactor / other) | live segments a sync (min / mean / max) | WAL bytes a commit | WAL `pwrite64` a commit |
|---|---|---|---|---|---|---|---|---|---|
| `payment`, alone | 2,000 | 1,991 | **1.00** | 3.98 | 0 | 1,991 / 0 | 3 / 4.00 / 4 | 2,407 | 1.00 |
| `new-order`, alone | 2,000 | 1,991 | 1.00 | 4.18 | 7 | 1,985 / 6 | 1 / 4.20 / 5 | 38,061 | 1.01 |
| `delivery`, alone | 2,000 | 555 | 0.28 | 0.91 | 2 | 522 / 33 | 1 / 3.29 / 4 | 12,222 | 0.28 |
| mix, 20 s | 15,034 | 13,746 | 0.91 | 1.81 | 14 | 13,727 / 19 | 1 / 1.98 / 3 | 16,623 | 0.92 |

The `strace -c` run (`sc`, whole run, load included) counts 59,042 `fdatasync`,
168 `fsync` and 28,374 `pwrite64`; it carries no phase split, so the table
above is the per-window evidence. The payment window holds no `fsync` (no
segment creation, so no roll), and no sync overlaps another: one sync a
commit, from the reactor thread, as in EQ-S2 (0.99, 5 segments, 4.97 calls).
**The deviation: the log held 4 live segments in `st`'s payment window and 5
in `u2`'s (EQ-S2: 5)**; the live count is a state of the log at the window, not of the
commit, and differs between runs of one load (checkpoint recycle timing).
The sync is `fdatasync` on every live segment of which one holds the bytes
(one `pwrite64` of 2.4 KB to the newest).

## Live segments per sync: duration and the 1-segment control (`st`, strace's clock)

Every `fdatasync` run of the trace, all windows, grouped by the number of
segments the sync visited (so the 1-segment row comes from the mix's and
`delivery`'s syncs, whose commits write between 0.1 KB and 38 KB, not from a
payment window):

| live segments a sync | syncs | mean us | p50 us | newest segment's `fdatasync`, mean us | each older segment's `fdatasync`, mean us |
|---|---|---|---|---|---|
| **1** | 1,668 | 1,697 | **150** | 1,697 | none |
| 2 | 11,411 | 693 | 196 | 481 | 211 |
| 3 | 1,288 | 2,877 | 258 | 1,623 | 627 |
| 4 | 4,140 | 627 | 325 | 135 | 164 |
| 5 | 446 | 549 | 411 | 110 | 110 |

The means at 1, 2 and 3 are dominated by a long tail (segment rolls inside
the mix, whose `fsync` and first sync after a roll are slow, and a host
disturbance); **the p50 is the figure to read: 150, 196, 258, 325, 411 us, a
step of about 50 to 85 us a segment, the 1-segment sync at 150 us (strace's
clock, which EQ-S2 measured inflating a 5-call sync by about 100 us)**. That
is the control ET-Q2 names, reached from the trace and not from a payment
window or an untraced run: the engine's untraced `commit.wal_flush` at one
live segment was **not reached** (no knob sets the live count, and the live
count in the commit windows was 2 to 5 in every run).

## Wait decomposition

For `payment` and `new-order` the sync is the whole of `commit.wal_flush`
(u2's `breakdown`: commit 331 to 356 us of a 462 us mean latency; lock and
disk_read 0, execution and parse the rest). Read, lock and socket waits are 0 in
the engine's breakdown; the remainder is execution and the client round trip.

## What this teaches

1. **The OLD for ET-S2 is `payment` 355.6 us and `new-order` 367.6 us of
   `commit.wal_flush` at 5 live segments, on `u2`**, one quiet run; its
   companion u1 (331.3 us, segment count unknown) bounds the noise at about 7 %.
   An ET-S2 delta under about 25 us (7 %) is not distinguishable from it.
2. **EQ-S2's attribution stands on the traced evidence**: one sync a
   commit, on one thread, `fdatasync` on every live segment, and a sync's
   p50 rising 50 to 85 us a segment from 1 to 5 segments.
3. **It does not stand cleanly on the engine's own untraced counter**: the
   one run at 2 files (u3) read as high as the run at 5. Whether that is host
   disturbance or the live count differing from the file count (a retired
   file kept, a file counted that the sync does not visit) is unverified; a
   run of ET-S2 should record, per sync, the segments visited next to
   `commit.wal_flush`.

## What was cut or not done

| item | reason |
|---|---|
| an untraced `commit.wal_flush` at 1 live segment | no knob sets the segment count; not reached in 6 untraced runs |
| a second quiet run at 5 segments | u4 to u6 ran inside another session's Debug build window (03:35 to 03:37 UTC; load average 8.2); the noise bound is u1 against u2 |
| archive of raw files | narrower measurement, `bench/README.md` rule 1b: nothing archived; the data remain in `~/bench-runs/et/s0/` (`u1`..`u6`, `st`, `sc`) |
| rows of 200, 1K and 10K (rule 9) | the flush is a fixed cost of the log's state and bytes, as EQ-S2 states |
| `perf`, `bpftrace` | not installed |
