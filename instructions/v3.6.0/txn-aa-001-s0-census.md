# TXN-AA-001-S0 - where a transaction's time goes at one warehouse: the perf archive's C02 cases read against the tree

The census of `workorder-txn-aa-001-what-a-contended-row-waits-for.md`, and
the report the operator asked for (`raft-marks-2026-12-04.md` §16): *"Review
overall whether there is room to optimize this project for the TPC-C
high-contention scenario. The performance reports are in the perf
archive."*, then *"For now, push it to the repo in report form, commit it
and reflect it on dev."* (given in Korean in a Claude Code session, rendered
here).

Written by CLA on worktree `review-tpcc-contention` from `5c7056b69`
(`origin/dev`, `v3.6.10-6-g5c7056b69`), documents only. **Nothing was
built, run or measured for this file.** Every figure is quoted from the perf
archive's file named beside it, read at the archive's `d1e0cef`; every
source statement is read in the tree at `5c7056b69`, whose `src/` and
`include/` are those of `d6b8084df` (`v3.6.11`, `origin/main`).

Tags: `[operator]` the operator's word; `[measured]` quoted from the
archive, with its file; `[source-read]` read in the tree, with `path:line`
at `5c7056b69`; `[derived]` arithmetic over figures quoted here;
`[assumed]` unverified; `[design]` CLA's, unbuilt.

## 0. The reading

**There is room, and at one warehouse most of it is not in the commit
path.** Once the device is quick, a C02 transaction waits longer for a row
(2.31 ms) than for its commit's sync (2.03 ms), and three things in the
engine lengthen that wait or add to it: a release that wakes every waiter
and has each run its statement again (2.52 lock waits a transaction), two
instance-wide `std::mutex` latches on which a reactor waits about 0.43 ms a
transaction and sleeps when it loses the window's, and a queue relation
whose deleted rows stay in its walk until a `PURGE` (Delivery's p50 38.8 s).
The commit path's remainder is mostly owned by orders already written.

Ranked by what C02 would gain, CLA's estimate, none of it measured as a
change:

| # | what | the figure behind it (`DBC-C02-ICR-KDS-0013`, rep 1) | whose decision |
|---|---|---|---|
| F1 | a release wakes every waiter; each re-runs its statement | 4.94 M conflicts, 2.52 waits a transaction at 0.92 ms | the operator's: `txn.md` §5's wake |
| F2 | a reactor waits on two instance-wide mutexes, and sleeps on one | window 204 us a transaction (89 us a wait), frame table 231 us | the operator's: AR0-M2 left the primitive undecided |
| F3 | a queue relation's delete-marked rows stay in its walk | "oldest new order" 0.44 to 0.91 ms; Delivery p50 38.8 s, 19.8 % of districts skipped | the operator's own: K1, hard invariant 11 |
| F4 | the hold is the whole call, and the call takes the hot row first | 1,422 Payments a second through one row; server CPU 896 us a transaction against 407 | part the driver's, part FS's |
| F5 | what the commit path still owes | 2.17 ms a recorded commit; 139 us of it after the sync is durable | owned, but for the 139 us |

## 1. What was read, and what it can say

- `[measured]` **The cell**: `scenarios/C02.json` - OLTP-C (TPC-C-shaped,
  unaudited), **1 warehouse, 16 terminals**, 4 delivery workers, 120 s ramp
  and 600 s measured, 3 repetitions. KDS at `cores = 8`, `durability =
  group`, `buffer_pool_frames = 131072`, `checkpoint_interval_ms = 5000`;
  PostgreSQL 17 at its defaults on 4 P-cores.
- `[measured]` **v3.6.4, three configurations on one day**:
  `reports/ckdbs-v3.6.4/2026-12-03-c02-pg-vs-kds-templates/report.md`
  (`DBC-C02-ICR-PGS-0001`, `-KDS-0011` templates on, `-KDS-0012` templates
  off).
- `[measured]` **v3.6.10 (`6d7bdcfcc`), `disk_queue = ring`, provisional,
  2 repetitions**: `cases/DBC-C02-ICR-KDS-0013/r1/case.json` and
  `raw/1/collect.json`, whose `sys.meta`, `sys.wait_stats` and statement
  statistics are read as end-minus-start deltas over the 600 s window.
- **The device's state differs by day**, as `bench/README.md` ("The
  device's state is not the engine's throughput") already records: one
  write's latency was 1.9 to 2.3 ms in `KDS-0013`'s run against 9.3 to
  11.1 ms in `KDS-0011`'s and 4.7 to 5.6 ms in PostgreSQL's. `KDS-0013`'s
  NOPM is not set beside the v3.6.4 report's.
- `[operator]` **"Under the same conditions PG now came out at about
  95,000."** (2026-12-04, said of NOPM beside `KDS-0013`'s 89,496; no case
  of it is in the archive at `d1e0cef`.) `[derived]` That puts KDS at about
  94 % of PostgreSQL on the quick device, against 90 % (templates on) in the
  v3.6.4 report: the ratio barely moved, so the gain from v3.6.4 to v3.6.10
  is mostly the device's.
- **What the figures cannot say.** Each finding's mechanism is read in the
  source and is consistent with the counters; none is confirmed by an A/B.
  §7 lists what is unverified.

## 2. The figures

`[measured]` v3.6.4, medians and ranges over 3 repetitions (the report's
tables):

| | PostgreSQL 17 | KDS templates on | KDS templates off |
|---|---|---|---|
| NOPM, median | 53,871 | 48,611 (90 %) | 42,021 (78 %) |
| commit wait a transaction | 0.94 - 1.04 ms | 7.45 - 8.56 ms | 6.97 - 10.69 ms |
| lock wait a transaction | 6.22 - 6.69 ms | 1.22 - 1.35 ms | 1.76 - 2.06 ms |
| server CPU a transaction | 404 - 407 us | 819 - 850 us | 666 - 711 us |
| device bytes a transaction | 26 - 27 KB | 42 - 46 KB | 42 - 46 KB |
| device `w_await` | 4.7 - 5.6 ms | 9.3 - 18.1 ms | 9.3 - 18.1 ms |
| NewOrder p50 | 1.1 ms | 3.4 - 3.6 ms | 2.6 - 3.0 ms |
| serialization aborts a repetition | 0 | 16 - 26 | 0 |

`[measured]` v3.6.10, `KDS-0013`, repetition 1 unless a range is given
(1,960,637 transactions in 600 s):

| | |
|---|---|
| NOPM | 89,496 and 87,866 (3,268 and 3,216 transactions a second) |
| waits a transaction (`sys.wait_stats`) | `app.lock_wait` 2.31 - 2.35 ms; `commit.wal_flush` 2.03 - 2.06 ms; `cpu.on_cpu` 1.11 ms; `sched.run_queue` 0.19 ms over 12.4 turns |
| lock waits | 2.52 a transaction, 0.92 ms each; 4.94 M conflicts in the window |
| server CPU a transaction | 641 us user + 255 us system; 74.8 voluntary context switches |
| log | 10.1 KB a transaction; 1.39 commits a sync; 296 segment rolls |
| checkpoints | 121, writing 1.99 M pages |
| page pins | 358.5 a transaction (`pool_hits`); 0.23 misses |
| Delivery | p50 38.8 s, p90 156 s, p99 192 s; 53,588 commits (89 a second, 4 workers); 19.8 % of districts skipped |
| serialization aborts | 31 and 54 |
| statements, mean | `CALL` 4.67 ms; `COMMIT` 2.29 ms; `DELETE FROM oc_new_order WHERE no_key = ?` 2.40 ms; `SELECT no_key ... ORDER BY no_key LIMIT 1` 0.91 ms |
| the same statements in PostgreSQL (`PGS-0001`) | `UPDATE oc_warehouse` 14.67 ms; `DELETE FROM oc_new_order` 0.125 ms; Delivery p50 2.6 ms |

`[measured]` The latch waits of the same repetition (`sys.meta`'s
`contention_*`, summed over the cores):

| latch kind | contended acquisitions | a transaction | waited | a transaction | a wait |
|---|---|---|---|---|---|
| `frame_table` | 358,277,586 | 182.7 | 452.0 s | 230.6 us | 1.26 us |
| `window` | 4,478,987 | 2.28 | 399.2 s | 203.6 us | 89.1 us |
| `lock_partition` | 2,383,146 | 1.22 | 0.78 s | 0.4 us | 0.33 us |
| `wal_stream` | 1,907,167 | 0.97 | 6.59 s | 3.4 us | 3.5 us |
| `lock_wait_for` | 178,738 | 0.09 | 0.04 s | 0.0 us | 0.24 us |

`[derived]` 851 s waited on the first two in a 600 s window of 8 reactors
is **17.7 % of every reactor's wall time**.

`[measured]` The commit wait's spans over the 232,296 commits that recorded
them (`cwf_*`): `w1_drain` 16 us, `w2_flush` 2.5 us, `w3_sync_wait`
1,298 us (59 %), `w4_sync` 735 us (34 %), `w5_resume` 139 us (6 %; its
maximum 29.7 ms).

## 3. F1 - a release wakes every waiter, and each runs its statement again

- `[source-read]` **An ask never queues.** A refused `TryAcquire` registers
  a wake slot on the unit that refused it (`src/txn/lock_table.cpp:599-606`),
  the statement parks on the slot under `app.lock_wait`
  (`src/server/command_dispatcher.cpp:1092-1095`), drops the registration
  when the park ends (`:1101-1106`) and is **dispatched again from its first
  byte** under a new transaction id.
- `[source-read]` **A release flips every slot on the unit**
  (`WakeWaiters`, `src/txn/lock_table.cpp:407-427`): *"A wake is not a
  grant: each woken waiter re-asks through `TryAcquire`, and those that
  still conflict register again"*. One of N woken waiters takes the row; the
  other N - 1 have parsed, bound and descended to be refused, and register
  again at the back of the unit's list, so there is no order among waiters
  and a statement arriving fresh competes with them on equal terms.
- `[source-read]` **The 1 s fault net is taken once a statement**
  (`:1020-1026`), so a waiter that keeps losing is refused, not served.
- `[measured]` 2.52 waits a transaction for a mix whose Payment and
  NewOrder each take the one `oc_warehouse` or `oc_district` row once.
  `[derived]` More than one wait a contended ask is the signature of waiters
  woken to lose.
- `[measured]` PostgreSQL waits **longer** for the row (6.2 to 6.7 ms
  against 1.2 to 2.1 ms in the v3.6.4 report) and still finishes more
  transactions: its waiters queue and are granted in turn, and its hold is
  shorter. The comparison is F4's.
- `[design]` **The candidate**: a release wakes the first waiter and those
  compatible with it; a woken waiter that runs again and does not take the
  unit passes the wake on; a waiter refused again keeps its place. "A wake
  is not a grant" stands - the woken statement still asks. It changes what
  `txn.md` §5 says a release does, which is the operator's to mark.
- **Owned by**: nothing. FS (`workorder-fs-hot-row-hold.md`, written, not
  opened) names "the holder first on the run queue" and "the holder's wait
  as a refusal" among its levers, not the wake.

## 4. F2 - a reactor waits on two instance-wide mutexes

- `[source-read]` **`Latch` is a `std::mutex` that tries, then blocks**
  (`include/kds/base/latch.hpp:71-92`). The header gives the reason: a WAL
  segment roll syncs under the stream latch, and a spinning waiter would
  burn a pinned reactor behind an `fsync` (`:26-33`). The same primitive
  serves every kind, including those whose sections never touch a device.
- `[source-read]` **The visibility window is one map under one latch**
  (`src/txn/instance_visibility.cpp`): `BeginCommit` (`:76`),
  `PublishCommit` (`:324`), `LookupCommit` (`:356`, a `find` in an
  `unordered_map` under the latch) and `Reclaim` (`:375`, two passes over
  the map under the latch, re-armed at `max(1024, 2 x size)`, `:436`).
- `[measured]` About 75 `LookupCommit`s a transaction
  (`load_c<n>_visibility_window_lookups`, 17.8 to 19.5 M a core) and 2.28
  contended acquisitions, **each waiting 89 us**.
- `[derived]` A hold of this latch is a hash probe, tens of nanoseconds; a
  wait of 89 us is the cost of sleeping a pinned reactor on a futex and
  waking it, not of the section. About 255,000 acquisitions a second
  colliding 3 % of the time gives the 7,470 waits a second counted.
  `[assumed]` That the 89 us is the sleep and not `Reclaim`'s hold: the
  arithmetic favours the sleep (a `Reclaim` over about a thousand entries is
  tens of microseconds, a few times a second), and no hold census
  (`KDS_LATCH_HOLD_CENSUS`, `latch.hpp:107-133`) was taken at C02.
- `[source-read]` **The frame table is one latch for the pool**: every
  fetch that hits takes it (`src/storage/device_page_store.cpp:2962`, the
  armed path), as does every unpin.
- `[measured]` 358.5 pins a transaction, 182.7 contended acquisitions,
  1.26 us each: the latch is contended half the time it is asked, and the
  waits are short because the holder is always about to leave.
  `known-gaps.md` KG-133 prices this latch at 2.8 to 6 % of CPU **at
  `cores = 2`**; at C02's 8 cores the wait alone is 9.4 % of reactor time.
- **These waits fall inside a hot row's hold**, so each also lengthens F1's
  queue: a Payment that sleeps 89 us on the window while it holds
  `oc_warehouse` holds it 89 us longer for fifteen others.
- `[design]` **The candidates**, smallest first: (a) a bounded spin before
  the park for the kinds whose sections do no device I/O - `window`,
  `frame_table`, `lock_partition` - leaving the futex for the WAL's; (b) a
  commit lookup that takes no latch (KG-120's memo, or a published window);
  (c) a frame table whose hit takes no instance-wide latch (CW's C1, never
  built: `instructions/v3.4.0/workorder-cw-optimistic-page-read.md`, closed
  at V0).
- **AR0-M2 left this undecided**
  (`instructions/v3.0.0/ar0-architecture-revision.md` §AR0-M2): *"A lock
  table's contention is not the WAL append's - nanoseconds, never a holder
  inside `fsync` - so the deletion does not refute (a). It means the
  implementation either re-introduces a spin primitive or uses
  `base/latch.hpp`. Not decided here."* The page latch already spins with a
  pause hint (`include/kds/storage/page_latch.hpp:51-55`).

## 5. F3 - a queue relation's delete-marked rows stay in its walk

- `[source-read]` **Nothing retires a deleted row but `PURGE`**: *"a
  delete-marked user row is retired only by `PURGE` (§4.1c), and nothing
  compacts a relation for space"* (`docs/spec/heap-and-tuple.md:371`), and a
  deleted key stays bound until then (`:222`; K1, hard invariant 11).
- `[measured]` `oc_new_order` is a btree the driver deletes from at the low
  end of each district's key range and inserts into at the high end.
  "The oldest new order of a district" (`SELECT no_key ... ORDER BY no_key
  LIMIT 1`) costs 0.44 ms in `KDS-0012`, 0.53 ms in `KDS-0011` and 0.91 ms
  in `KDS-0013`, rising with the deletes each run had made.
  `[assumed]` That the walk passes every delivered order since the load: it
  is what the spec implies and what the three figures agree with; no
  pages-visited counter was read and no `PURGE` A/B was run.
- `[measured]` The `DELETE` of that row is 2.40 ms in `KDS-0013` (0.54 ms
  and up in the v3.6.4 cases) against PostgreSQL's 0.125 ms: four delivery
  workers pick the same oldest row and all but one lose (F1), and each
  delete-marked slot a walk passes asks the window for its deleter (F2).
- `[measured]` **In `KDS-0013` Delivery cannot keep up**: 89 commits a
  second from 4 workers, p90 156 s against the 80 s the benchmark allows,
  19.8 % of districts skipped against 1 %. The cost grows with the run's
  length, without bound.
- **Whose it is.** Retiring a deleted row unasked widens K1's one
  exception. It is the operator's own word, and `[quiet-wrong]`: a key freed
  while a reader can still see its row is a wrong answer.

## 6. F4 and F5 - the hold, and what the commit path still owes

- `[measured]` **F4. The driver's Payment template updates `oc_warehouse`
  in its first statement** (`harness/oltpc/src/tmpl.rs`, `oc_pay`), so the
  hot row is held for the whole call. `[derived]` 1,422 Payments a second
  through one row is a mean hold of at most 0.70 ms: the row is near
  saturation, and everything a reactor does inside the call is hold.
  "The hot row last" is FS's lever and the driver's change, to be made for
  both engines.
- `[source-read]` **At `group` the row is already released before the
  sync**: `FinishCommitBody` publishes the commit and releases the locks
  (`src/txn/manager.cpp:346`) when the commit record is appended; only the
  reply waits for the sync. FS's list still names "release before the sync"
  as a lever; it is built. A shorter commit path does not shorten the hold.
- `[measured]` **F5.** Of 2.17 ms a recorded commit, 93 % is the sync in
  flight and the commit's own; 139 us is between the sync's durability and
  the task's resume. Device writes were 111 MB a second: the log about 33,
  zero-filled segment bodies about 33 (296 rolls of 64 MiB), checkpoint
  writes about 27. **Owned**: the segment body by KG-506 (the pool built by
  WAL-AB and deleted at v3.6.9), the cadence by WAL-AD-001 (closed: 5,000 ms
  kept), the record sizes by WAL-AC-001 and WAL-AE-001, the wait outside the
  sync by GC, GE and GF (closed narrow, nothing built). **Not owned**: the
  139 us of `w5_resume`.
- `[measured]` **Server CPU a transaction is about twice PostgreSQL's**
  (896 against 407 us), part of it F1's re-runs and F2's futex traffic. By
  `raft-marks-2026-12-04.md` §13 CPU is a diagnostic, not a bar; it is here
  because at a saturated row CPU inside the hold is throughput.

## 7. What is not verified

1. That the window's 89 us is a sleep and not `Reclaim`'s hold (§4).
2. That the queue walk passes every deleted row (§5).
3. Which statements the 2.52 waits a transaction fall on; the split between
   Payment, NewOrder and Delivery's `DELETE` is not in the archive's files.
4. Why templates-on aborts 16 to 54 times a repetition with a
   serialization failure, where templates-off and PostgreSQL abort 0.
5. That `KDS-0013` against the operator's 95,000 is one drive state; the
   PostgreSQL case is not in the archive at `d1e0cef`.
6. Every candidate's gain. None was built.

## 8. The order CLA proposes

1. **F2 (a), the bounded spin**: the smallest change, switchable, read by
   counters that exist (`contention_window_wait_us` and its siblings).
2. **F1, the wake**: switchable beside today's.
3. **F3, the decision**: what the engine may do for a queue relation
   without widening K1, and what waits for the operator's own word.
4. **F4, the hold**: FS's census taken at C02 rather than at scenario 5.

Each is a stage of `workorder-txn-aa-001-what-a-contended-row-waits-for.md`.
**No stage's premise is re-measured on the host this file was written on**:
it has 4 cores and cannot run C02's cell (`cores = 8`, 16 terminals); the
measurement is the archive's harness's, on the measurement host.
